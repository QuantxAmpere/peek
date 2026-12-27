#include "core/FileDetails.hpp"

#include <grp.h>
#include <pwd.h>
#include <QFile>
#include <QVariantMap>
#include <array>

#include "core/Format.hpp"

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

}  // namespace

void addDetail(QVariantList& rows, const QString& label, const QString& value) {
  rows.append(QVariantMap{{u"label"_s, label}, {u"value"_s, value}});
}

QVariantList describeFile(const FileInfo& info) {
  QVariantList rows;
  const auto add = [&rows](const QString& label, const QString& value) { addDetail(rows, label, value); };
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

}  // namespace peek
