#include "core/FileInfo.hpp"

#include <fcntl.h>
#include <gio/gio.h>
#include <unistd.h>
#include <QMimeDatabase>
#include <algorithm>
#include <array>
#include <cerrno>
#include <climits>
#include <memory>
#include <string_view>

#include "core/FileUri.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr qsizetype kHeadSize = 4096;

struct GFree {
  void operator()(void* pointer) const { g_free(pointer); }
};

struct GUnref {
  void operator()(void* object) const { g_object_unref(object); }
};

// The place where GVfs shows a remote file in the file system, if it is mounted there.
QByteArray mountedPath(const QByteArray& uri) {
  const std::unique_ptr<GFile, GUnref> file(g_file_new_for_uri(uri.constData()));
  const std::unique_ptr<char, GFree> path(g_file_get_path(file.get()));
  return {path.get()};
}

QByteArray readLink(const QByteArray& path) {
  QByteArray target(PATH_MAX, Qt::Uninitialized);
  const ssize_t length = readlink(path.constData(), target.data(), static_cast<size_t>(target.size()));
  target.truncate(length > 0 ? length : 0);
  return target;
}

Result<QByteArray> readHead(const QByteArray& path) {
  // Without O_NONBLOCK, a file that turned into a pipe since the check would hang here.
  const int file = open(path.constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOCTTY);
  if (file < 0) return std::unexpected(Error::fromErrno(errno));
  QByteArray head(kHeadSize, Qt::Uninitialized);
  qsizetype filled = 0;
  while (filled < kHeadSize) {
    const ssize_t count = read(file, head.data() + filled, static_cast<size_t>(kHeadSize - filled));
    if (count <= 0) break;
    filled += count;
  }
  close(file);
  head.truncate(filled);
  return head;
}

QMimeType detectMime(const FileInfo& info) {
  const QMimeDatabase database;
  if (!info.exists) return database.mimeTypeForName(u"application/octet-stream"_s);
  if (info.isFolder()) return database.mimeTypeForName(u"inode/directory"_s);
  if (S_ISCHR(info.stat.stx_mode)) return database.mimeTypeForName(u"inode/chardevice"_s);
  if (S_ISBLK(info.stat.stx_mode)) return database.mimeTypeForName(u"inode/blockdevice"_s);
  if (S_ISFIFO(info.stat.stx_mode)) return database.mimeTypeForName(u"inode/fifo"_s);
  if (S_ISSOCK(info.stat.stx_mode)) return database.mimeTypeForName(u"inode/socket"_s);

  const QMimeType both = database.mimeTypeForFileNameAndData(info.name(), info.head);
  // Some endings mean two things, such as .ts for TypeScript and for video. A file of text is never a video.
  const QMimeType content = database.mimeTypeForData(info.head);
  const bool isText = content.inherits(u"text/plain"_s) && !info.head.isEmpty();
  const bool saysMedia = both.name().startsWith("video/"_L1) || both.name().startsWith("audio/"_L1);
  if (!isText || !saysMedia || both.inherits(u"text/plain"_s)) return both;
  for (const QMimeType& candidate : database.mimeTypesForFileName(info.name())) {
    if (candidate.inherits(u"text/plain"_s)) return candidate;
  }
  return content;
}

}  // namespace

QString FileInfo::name() const {
  return displayName(uri);
}

FileKey FileInfo::key() const {
  return {.uri = uri,
          .size = stat.stx_size,
          .modifiedNs = stat.stx_mtime.tv_sec * 1'000'000'000 + stat.stx_mtime.tv_nsec};
}

bool looksLikeText(QByteArrayView head) {
  if (head.isEmpty()) return false;
  if (head.startsWith("\xff\xfe") || head.startsWith("\xfe\xff")) return true;
  // A log may have colors, and a listing form feeds.
  static constexpr std::string_view kUsual = "\t\n\r\f\b\x1b";
  const bool hasControls = std::ranges::any_of(
      head, [](char each) { return (each >= 0 && each < ' ' && !kUsual.contains(each)) || each == 0x7f; });
  if (hasControls) return false;
  // The last character may have been cut in the middle.
  for (qsizetype cut = 0; cut < std::min<qsizetype>(4, head.size()); ++cut) {
    if (QUtf8StringView(head.chopped(cut)).isValidUtf8()) return true;
  }
  return false;
}

FileInfo probeFile(const QByteArray& uri) {
  FileInfo info;
  info.uri = uri;
  info.path = pathFromUri(uri).value_or(QByteArray());
  if (info.path.isEmpty()) info.path = mountedPath(uri);
  if (!info.isLocal()) {
    info.problem = Error{.kind = Error::Kind::kUnsupported, .detail = {}};
    info.mime = QMimeDatabase().mimeTypeForFile(info.name(), QMimeDatabase::MatchExtension);
    return info;
  }

  struct statx link{};
  if (statx(AT_FDCWD, info.path.constData(), AT_SYMLINK_NOFOLLOW, STATX_TYPE, &link) == 0) {
    info.isSymlink = S_ISLNK(link.stx_mode);
  }
  if (info.isSymlink) info.linkTarget = readLink(info.path);

  constexpr unsigned kWanted = STATX_BASIC_STATS | STATX_BTIME;
  info.exists = statx(AT_FDCWD, info.path.constData(), 0, kWanted, &info.stat) == 0;
  if (!info.exists) info.problem = Error::fromErrno(errno);
  if (info.isRegular()) {
    if (auto head = readHead(info.path)) {
      info.head = *std::move(head);
    } else {
      info.problem = std::move(head).error();
    }
  }
  info.isText = looksLikeText(info.head);
  info.mime = detectMime(info);
  return info;
}

}  // namespace peek
