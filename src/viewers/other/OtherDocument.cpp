#include "viewers/other/OtherDocument.hpp"

#include <grp.h>
#include <pwd.h>
#include <QFile>
#include <QVariantMap>
#include <array>

#include "core/Format.hpp"
#include "shell/Launcher.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr std::size_t kNameBuffer = 4096;

QString userName(uid_t id) {
  std::array<char, kNameBuffer> buffer{};
  passwd entry{};
  passwd* found = nullptr;
  getpwuid_r(id, &entry, buffer.data(), buffer.size(), &found);
  return found == nullptr ? QString::number(id) : QString::fromLocal8Bit(found->pw_name);
}

QString groupName(gid_t id) {
  std::array<char, kNameBuffer> buffer{};
  group entry{};
  group* found = nullptr;
  getgrgid_r(id, &entry, buffer.data(), buffer.size(), &found);
  return found == nullptr ? QString::number(id) : QString::fromLocal8Bit(found->gr_name);
}

QVariantList describe(const FileInfo& info) {
  QVariantList rows;
  const auto add = [&rows](const QString& label, const QString& value) {
    rows.append(QVariantMap{{u"label"_s, label}, {u"value"_s, value}});
  };
  if (!info.isLocal()) {
    add(u"Address"_s, QString::fromUtf8(info.uri));
    return rows;
  }
  const struct statx& stat = info.stat;
  if (info.isRegular()) {
    const QString exact = formatSizeExact(stat.stx_size);
    add(u"Size"_s, stat.stx_size < 1000 ? exact : formatSize(stat.stx_size) + u" ("_s + exact + u')');
  }
  if (info.isSymlink) {
    const QString target = QFile::decodeName(info.linkTarget);
    add(u"Link to"_s, info.isBrokenLink() ? target + u" (missing)"_s : target);
  }
  if (info.exists) {
    if (S_ISCHR(stat.stx_mode) || S_ISBLK(stat.stx_mode)) {
      add(u"Device"_s, u"%1, %2"_s.arg(stat.stx_rdev_major).arg(stat.stx_rdev_minor));
    }
    add(u"Permissions"_s, formatPermissions(stat.stx_mode) + u"  "_s + formatMode(stat.stx_mode));
    add(u"Owner"_s, userName(stat.stx_uid) + u" : "_s + groupName(stat.stx_gid));
    add(u"Changed"_s, formatTime(stat.stx_mtime.tv_sec));
    add(u"Opened"_s, formatTime(stat.stx_atime.tv_sec));
    if ((stat.stx_mask & STATX_BTIME) != 0) add(u"Created"_s, formatTime(stat.stx_btime.tv_sec));
  }
  add(u"Path"_s, QFile::decodeName(info.path));
  return rows;
}

}  // namespace

const ViewerType OtherDocument::kType = {
    .name = "other",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Other/OtherView.qml"_s),
    .match = [](const FileInfo&) { return 1; },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<OtherDocument>(info, context);
    },
    .preload = Preload::kAlways,
    .keys = KeyGroup::kDocument,
};

OtherDocument::OtherDocument(const FileInfo& info, const Context& context)
    : Document(info), jobs_(context.jobs) {
  QString facts = kind();
  if (info.isRegular()) facts += u" · "_s + formatSize(info.stat.stx_size);
  setFacts(facts);
}

void OtherDocument::load(JobPriority priority) {
  reading_ = jobs_.run(
      priority, this,
      [info = info()](const std::stop_token&) {
        return Data{.details = describe(info), .hex = HexDump::make(info.head)};
      },
      [this](Data data) {
        data_ = std::move(data);
        Q_EMIT loaded();
        setStage(Stage::kReady);
      });
}

void OtherDocument::activate() {
  reading_.setPriority(JobPriority::kInteractive);
  if (info().isFolder()) return;  // Return goes into it, if it comes from Thunar
  // The answer may have changed since the last time.
  asking_ = jobs_.run(
      JobPriority::kInteractive, this,
      [info = info()](const std::stop_token&) {
        const auto program = launcher::findProgram(info, {});
        return program ? program->name : QString();
      },
      [this](const QString& program) {
        program_ = program;
        Q_EMIT programChanged();
      });
}

QString OtherDocument::kind() const {
  if (info().isBrokenLink()) return u"Broken link"_s;
  const QString comment = info().mime.comment();
  return comment.isEmpty() ? u"File"_s : comment.first(1).toUpper() + comment.sliced(1);
}

QString OtherDocument::note() const {
  if (!info().isLocal()) return u"Only files on this computer have a preview."_s;
  if (info().problem && !info().isBrokenLink()) return errorSentence(info().problem->kind);
  return {};
}

}  // namespace peek
