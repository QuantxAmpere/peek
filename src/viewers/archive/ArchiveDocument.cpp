#include "viewers/archive/ArchiveDocument.hpp"

#include <QSet>
#include <cmath>

#include "core/Format.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr qint64 kMostPreloaded = qint64{256} << 20;

const QSet<QString>& types() {
  static const QSet<QString> kTypes = {
      u"application/zip"_s,
      u"application/x-7z-compressed"_s,
      u"application/vnd.rar"_s,
      u"application/x-rar"_s,
      u"application/x-rar-compressed"_s,
      u"application/x-tar"_s,
      u"application/x-compressed-tar"_s,
      u"application/x-bzip-compressed-tar"_s,
      u"application/x-bzip2-compressed-tar"_s,
      u"application/x-xz-compressed-tar"_s,
      u"application/x-zstd-compressed-tar"_s,
      u"application/x-lzma-compressed-tar"_s,
      u"application/x-lz4-compressed-tar"_s,
      u"application/x-lzip-compressed-tar"_s,
      u"application/x-tarz"_s,
      u"application/gzip"_s,
      u"application/x-xz"_s,
      u"application/zstd"_s,
      u"application/x-bzip"_s,
      u"application/x-bzip2"_s,
      u"application/x-lzma"_s,
      u"application/x-lz4"_s,
      u"application/x-lzip"_s,
      u"application/x-compress"_s,
      u"application/vnd.efi.iso"_s,
      u"application/x-cd-image"_s,
      u"application/x-cpio"_s,
      u"application/x-cpio-compressed"_s,
      u"application/x-archive"_s,
      u"application/vnd.debian.binary-package"_s,
      u"application/x-deb"_s,
      u"application/x-rpm"_s,
      u"application/x-lha"_s,
      u"application/java-archive"_s,
      u"application/x-java-archive"_s,
      u"application/vnd.android.package-archive"_s,
      u"application/x-xpinstall"_s,
      u"application/vnd.ms-cab-compressed"_s,
      u"application/x-xar"_s,
  };
  return kTypes;
}

QString amount(qint64 count, const QString& one, const QString& many) {
  return formatCount(static_cast<std::uint64_t>(count)) + u' ' + (count == 1 ? one : many);
}

}  // namespace

const ViewerType ArchiveDocument::kType = {
    .name = "archive",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Archive/ArchiveView.qml"_s),
    .match =
        [](const FileInfo& info) {
          if (!info.isLocal() || !info.isRegular() || info.stat.stx_size == 0) return 0;
          if (types().contains(info.mime.name())) return 10;
          // Many formats are a ZIP file inside. It is better to see that than nothing.
          return info.mime.inherits(u"application/zip"_s) || info.head.startsWith("PK\x03\x04") ? 5 : 0;
        },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<ArchiveDocument>(info, context);
    },
    .preload = Preload::kAfterPause,
    .keys = KeyGroup::kDocument,
    .warmUp = ":/qt/qml/Peek/Viewers/Archive/warmup.zip",
};

ArchiveDocument::ArchiveDocument(const FileInfo& info, const Context& context)
    : Document(info), jobs_(context.jobs), rows_(context.jobs) {
  setFacts(info.mime.comment() + u" · "_s + formatSize(info.stat.stx_size));
}

void ArchiveDocument::load(JobPriority priority) {
  read(priority, priority == JobPriority::kPreload ? kMostPreloaded : 0);
}

void ArchiveDocument::activate() {
  reading_.setPriority(JobPriority::kInteractive);
  isActive_ = true;
  if (isAtLimit_) read(JobPriority::kInteractive, 0);
}

void ArchiveDocument::deactivate() {
  isActive_ = false;
  // It is in memory for a while longer, but nobody waits for the rest.
  if (!listing_.isDone) {
    reading_.cancel();
    isAtLimit_ = true;
  }
}

void ArchiveDocument::read(JobPriority priority, qint64 most) {
  isAtLimit_ = false;
  reading_ = jobs_.run(
      priority, this,
      [path = info().path, most](const std::stop_token& stop, Emitter<Result<ArchiveListing>>& emit) {
        return ArchiveReader(path, most, stop, [&](ArchiveListing listing) { emit(std::move(listing)); })
            .read();
      },
      [this, most](Result<ArchiveListing> listing) {
        take(std::move(listing));
        if (most > 0 && isActive_ && isAtLimit_) read(JobPriority::kInteractive, 0);
      });
}

void ArchiveDocument::take(Result<ArchiveListing> listing) {
  if (!listing) {
    fail(listing.error());
    return;
  }
  isAtLimit_ = listing->isAtLimit;
  // Reading it again after preloading begins with less than what is there already.
  const bool isLess = listing_.tree && !listing->isDone && listing->tree->size() < listing_.tree->size();
  if (isLess) return;
  listing_ = *std::move(listing);
  rows_.setTree(listing_.tree);

  const ArchiveTree& tree = *listing_.tree;
  const auto size = static_cast<double>(info().stat.stx_size);
  const auto unpacked = static_cast<double>(tree.total().size);
  QString facts = info().mime.comment() + u" · "_s + amount(tree.files(), u"file"_s, u"files"_s) + u" · "_s +
                  formatSize(info().stat.stx_size);
  if (unpacked > 0)
    facts += u" · %1 unpacked"_s.arg(formatSize(static_cast<std::uint64_t>(tree.total().size)));
  // Only at the end is it known how much there is.
  if (unpacked > size && listing_.isDone && !listing_.isCut)
    facts += u" · %1 %"_s.arg(std::lround(size / unpacked * 100));
  if (tree.hasEncrypted()) facts += u" · encrypted"_s;
  setFacts(facts);
  setStage(listing_.isDone ? Stage::kReady : Stage::kPartial);
  Q_EMIT listed();
}

QString ArchiveDocument::note() const {
  if (listing_.damage) return u"The archive is damaged. This is what could be read."_s;
  if (listing_.isCut)
    return u"Only the first %1 files are shown."_s.arg(
        formatCount(static_cast<std::uint64_t>(listing_.tree->files())));
  return {};
}

qint64 ArchiveDocument::memoryCost() const {
  return listing_.tree ? listing_.tree->memoryCost() : 0;
}

}  // namespace peek
