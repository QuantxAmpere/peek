#include "viewers/folder/FolderDocument.hpp"

#include <unistd.h>
#include <QFile>
#include <QStorageInfo>
#include <algorithm>

#include "core/FileDetails.hpp"
#include "core/Format.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

QString amount(qint64 count, const QString& one, const QString& many) {
  return formatCount(static_cast<std::uint64_t>(count)) + u' ' + (count == 1 ? one : many);
}

QString access(const QByteArray& path) {
  const bool canRead = ::access(path.constData(), R_OK | X_OK) == 0;
  const bool canWrite = ::access(path.constData(), W_OK | X_OK) == 0;
  if (canRead) return canWrite ? u"You can read and write"_s : u"You can only read"_s;
  return canWrite ? u"You can write, but not see what is in it"_s : u"You cannot open it"_s;
}

QVariantList describeFolder(const FileInfo& info) {
  QVariantList rows = describeFile(info);
  addDetail(rows, u"Access"_s, access(info.path));
  const QStorageInfo storage(QFile::decodeName(info.path));
  if (storage.isValid() && storage.bytesTotal() > 0) {
    addDetail(rows, u"File system"_s,
              u"%1, %2 free of %3"_s.arg(QString::fromLatin1(storage.fileSystemType()),
                                         formatSize(static_cast<std::uint64_t>(storage.bytesAvailable())),
                                         formatSize(static_cast<std::uint64_t>(storage.bytesTotal()))));
  }
  return rows;
}

QVariantMap share(const QString& name, qint64 bytes, qint64 all) {
  return {{u"name"_s, name},
          {u"share"_s, all > 0 ? static_cast<double>(bytes) / static_cast<double>(all) : 0.0},
          {u"size"_s, formatSize(static_cast<std::uint64_t>(bytes))}};
}

}  // namespace

const ViewerType FolderDocument::kType = {
    .name = "folder",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Folder/FolderView.qml"_s),
    .match = [](const FileInfo& info) { return info.isLocal() && info.isFolder() ? 10 : 0; },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<FolderDocument>(info, context);
    },
    .preload = Preload::kAlways,
    .keys = KeyGroup::kDocument,
    .warmUp = ".",
};

FolderDocument::FolderDocument(const FileInfo& info, const Context& context)
    : Document(info), jobs_(context.jobs) {
  setFacts(u"Folder"_s);
}

void FolderDocument::load(JobPriority priority) {
  describing_ = jobs_.run(
      priority, this, [info = info()](const std::stop_token&) { return describeFolder(info); },
      [this](const QVariantList& details) {
        details_ = details;
        Q_EMIT loaded();
        if (stage() == Stage::kLoading) setStage(Stage::kPartial);
      });
  reading_ = jobs_.run(
      priority, this,
      [path = info().path](const std::stop_token& stop) { return FolderEntries::read(path, stop); },
      [this](Result<FolderEntries> entries) {
        if (!entries) {
          fail(entries.error());
          return;
        }
        const qint64 files = entries->count - entries->folders;
        QString facts = amount(entries->folders, u"folder"_s, u"folders"_s) + u" · "_s +
                        amount(files, u"file"_s, u"files"_s);
        if (entries->hidden > 0)
          facts += u" · %1 hidden"_s.arg(formatCount(static_cast<std::uint64_t>(entries->hidden)));
        setFacts(facts);
        rows_.setEntries(*std::move(entries));
        hasEntries_ = true;
        setStage(Stage::kReady);
        if (isActive_) count();
      });
}

void FolderDocument::activate() {
  describing_.setPriority(JobPriority::kInteractive);
  reading_.setPriority(JobPriority::kInteractive);
  isActive_ = true;
  if (hasEntries_ && !count_.isDone) count();
}

void FolderDocument::deactivate() {
  isActive_ = false;
  counting_.cancel();
}

void FolderDocument::count() {
  std::vector<QByteArray> folders;
  for (const FolderEntry& entry : rows_.entries().shown) {
    if (!entry.isFolder) break;
    folders.push_back(entry.name);
  }
  counting_ = jobs_.run(
      JobPriority::kInteractive, this,
      [path = info().path, folders = std::move(folders)](const std::stop_token& stop,
                                                         Emitter<FolderCount>& emit) {
        FolderCount last;
        FolderCounter(path, folders).run(stop, [&](FolderCount count) {
          if (count.isDone)
            last = std::move(count);
          else
            emit(std::move(count));
        });
        return last;
      },
      [this](FolderCount count) {
        rows_.setSizes(std::move(count.sizes));
        count_ = std::move(count);
        Q_EMIT counted();
      });
}

qint64 FolderDocument::memoryCost() const {
  constexpr qint64 kPerEntry = 100;
  return static_cast<qint64>(rows_.entries().shown.size()) * kPerEntry;
}

QString FolderDocument::files() const {
  return formatCount(static_cast<std::uint64_t>(count_.files));
}

QString FolderDocument::folders() const {
  return formatCount(static_cast<std::uint64_t>(count_.folders));
}

QString FolderDocument::size() const {
  return formatSize(static_cast<std::uint64_t>(count_.bytes));
}

QString FolderDocument::onDisk() const {
  return formatSize(static_cast<std::uint64_t>(count_.onDisk));
}

QString FolderDocument::leftOut() const {
  QStringList parts;
  if (count_.unreadable > 0)
    parts << amount(count_.unreadable, u"folder could not be read"_s, u"folders could not be read"_s);
  if (count_.otherSystems > 0)
    parts << amount(count_.otherSystems, u"other file system left out"_s, u"other file systems left out"_s);
  return parts.join(u"\n"_s);
}

QVariantList FolderDocument::kinds() const {
  std::vector<std::pair<qint64, FileKind>> all;
  for (std::size_t i = 0; i < kFileKinds; ++i) {
    if (count_.kinds.at(i) > 0) all.emplace_back(count_.kinds.at(i), static_cast<FileKind>(i));
  }
  std::ranges::sort(all, std::greater());
  QVariantList list;
  for (const auto& [bytes, kind] : all)
    list.append(share(QString::fromLatin1(kindName(kind)), bytes, count_.bytes));
  return list;
}

QVariantList FolderDocument::largest() const {
  QVariantList list;
  for (const FolderShare& each : count_.largest) {
    if (each.bytes == 0) break;
    QVariantMap row = share(QFile::decodeName(each.name), each.bytes, count_.bytes);
    row.insert(u"folder"_s, each.isFolder);
    list.append(row);
  }
  return list;
}

}  // namespace peek
