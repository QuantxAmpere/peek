#include "viewers/archive/ZipDirectory.hpp"

#include <sys/stat.h>
#include <unistd.h>
#include <QDateTime>
#include <QtEndian>
#include <algorithm>
#include <cerrno>

#include "viewers/archive/Names.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr quint32 kEndMark = 0x06054b50;
constexpr quint32 kEnd64Mark = 0x06064b50;
constexpr quint32 kLocator64Mark = 0x07064b50;
constexpr quint32 kEntryMark = 0x02014b50;
constexpr qsizetype kEndSize = 22;
constexpr qsizetype kLocator64Size = 20;
constexpr qsizetype kEnd64Size = 56;
constexpr qsizetype kEntrySize = 46;
constexpr qint64 kLongestComment = 65'535;
constexpr qint64 kMostDirectory = qint64{1} << 30;
constexpr qint64 kSee64 = 0xffffffff;  // the number is too large and stands somewhere else

template <typename Number>
Number at(QByteArrayView data, qsizetype place) {
  return qFromLittleEndian<Number>(data.sliced(place, sizeof(Number)).data());
}

Error broken(const QString& detail) {
  return {.kind = Error::Kind::kBroken, .detail = detail};
}

Result<QByteArray> readAt(int file, qint64 place, qint64 size, const std::stop_token& stop) {
  constexpr qint64 kAtOnce = 1 << 20;
  if (place < 0 || size < 0 || size > kMostDirectory)
    return std::unexpected(broken(u"The list of files is damaged."_s));
  QByteArray data(size, Qt::Uninitialized);
  for (qint64 done = 0; done < size;) {
    if (stop.stop_requested()) return std::unexpected(Error{.kind = Error::Kind::kCancelled, .detail = {}});
    const auto wanted = static_cast<std::size_t>(std::min(kAtOnce, size - done));
    const ssize_t got = pread(file, data.data() + done, wanted, place + done);
    if (got < 0 && errno == EINTR) continue;
    if (got < 0) return std::unexpected(Error::fromErrno(errno));
    if (got == 0) return std::unexpected(broken(u"The file ends too early."_s));
    done += got;
  }
  return data;
}

struct Directory {
  qint64 place = 0;
  qint64 size = 0;
};

Result<Directory> findDirectory(int file, const std::stop_token& stop) {
  struct stat info{};
  if (fstat(file, &info) != 0) return std::unexpected(Error::fromErrno(errno));
  const qint64 tailSize = std::min<qint64>(info.st_size, kLongestComment + kEndSize + kLocator64Size);
  const qint64 tailPlace = info.st_size - tailSize;
  auto tail = readAt(file, tailPlace, tailSize, stop);
  if (!tail) return std::unexpected(tail.error());

  qsizetype end = tail->size() - kEndSize;
  while (end >= 0 && at<quint32>(*tail, end) != kEndMark)
    --end;
  if (end < 0) return std::unexpected(broken(u"The list of files at the end is missing."_s));
  Directory directory{.place = at<quint32>(*tail, end + 16), .size = at<quint32>(*tail, end + 12)};
  qint64 behind = tailPlace + end;  // the list ends here

  const qsizetype locator = end - kLocator64Size;
  if (locator >= 0 && at<quint32>(*tail, locator) == kLocator64Mark) {
    auto end64 = readAt(file, at<qint64>(*tail, locator + 8), kEnd64Size, stop);
    if (!end64) return std::unexpected(end64.error());
    if (at<quint32>(*end64, 0) != kEnd64Mark)
      return std::unexpected(broken(u"The list of files is damaged."_s));
    directory = {.place = at<qint64>(*end64, 48), .size = at<qint64>(*end64, 40)};
    behind = at<qint64>(*tail, locator + 8);
  }
  // Programs that unpack themselves have something in front that the places do not count.
  if (directory.size >= 0 && directory.size <= behind) directory.place = behind - directory.size;
  return directory;
}

// The time of this place, as DOS wrote it. Finding out when a day began takes microseconds, and most files
// have the same few days.
class Times {
 public:
  qint64 read(quint16 date, quint16 time) {
    if (date != date_) {
      date_ = date;
      const int year = 1980 + (date >> 9);
      const int month = (date >> 5) & 15;
      const QDate day(year, month, date & 31);
      midnight_ = day.isValid() ? day.startOfDay().toSecsSinceEpoch() : -1;
    }
    if (midnight_ < 0) return -1;
    const int hours = time >> 11;
    const int minutes = (time >> 5) & 63;
    return midnight_ + (qint64{hours} * 3600) + (qint64{minutes} * 60) + (qint64{time & 31} * 2);
  }

 private:
  quint16 date_ = 0;  // is no day
  qint64 midnight_ = -1;
};

// What did not fit into the old fields.
void readExtras(QByteArrayView extras, ArchiveEntry& entry, QByteArray& name) {
  constexpr quint16 kLarge = 0x0001;
  constexpr quint16 kUnixTime = 0x5455;
  constexpr quint16 kUnicodeName = 0x7075;
  constexpr qsizetype kNameStart = 5;  // behind a version and a checksum
  while (extras.size() >= 4) {
    const auto kind = at<quint16>(extras, 0);
    const qsizetype size = at<quint16>(extras, 2);
    if (size > extras.size() - 4) return;
    const QByteArrayView data = extras.sliced(4, size);
    extras = extras.sliced(4 + size);
    if (kind == kLarge) {
      qsizetype place = 0;
      for (qint64* number : {&entry.size, &entry.packed}) {
        if (*number != kSee64 || place + 8 > data.size()) continue;
        *number = std::max<qint64>(0, at<qint64>(data, place));
        place += 8;
      }
    } else if (kind == kUnixTime && data.size() >= 5 && (static_cast<unsigned char>(data[0]) & 1U) != 0) {
      entry.modified = at<qint32>(data, 1);
    } else if (kind == kUnicodeName && data.size() > kNameStart) {
      name = data.sliced(kNameStart).toByteArray();
    }
  }
}

}  // namespace

Result<void> readZipDirectory(
    int file, const std::stop_token& stop,
    const std::function<bool(const QByteArray& name, const ArchiveEntry& entry)>& add) {
  const auto directory = findDirectory(file, stop);
  if (!directory) return std::unexpected(directory.error());
  const auto data = readAt(file, directory->place, directory->size, stop);
  if (!data) return std::unexpected(data.error());
  constexpr int kBetweenChecks = 1024;
  int done = 0;
  Times times;
  for (qsizetype place = 0; place + kEntrySize <= data->size();) {
    if (++done % kBetweenChecks == 0 && stop.stop_requested())
      return std::unexpected(Error{.kind = Error::Kind::kCancelled, .detail = {}});
    const QByteArrayView fields = QByteArrayView(*data).sliced(place, kEntrySize);
    if (at<quint32>(fields, 0) != kEntryMark)
      return std::unexpected(broken(u"The list of files is damaged."_s));
    const qsizetype nameSize = at<quint16>(fields, 28);
    const qsizetype extraSize = at<quint16>(fields, 30);
    const qsizetype commentSize = at<quint16>(fields, 32);
    if (place + kEntrySize + nameSize + extraSize > data->size())
      return std::unexpected(broken(u"The list of files ends too early."_s));
    const unsigned mode = at<quint32>(fields, 38) >> 16U;
    QByteArray name = data->sliced(place + kEntrySize, nameSize);
    ArchiveEntry entry{.size = at<quint32>(fields, 24),
                       .packed = at<quint32>(fields, 20),
                       .modified = times.read(at<quint16>(fields, 14), at<quint16>(fields, 12)),
                       .isFolder = name.endsWith('/') || name.endsWith('\\'),
                       .isLink = S_ISLNK(mode),
                       .isEncrypted = (at<quint16>(fields, 8) & 1U) != 0};
    readExtras(QByteArrayView(*data).sliced(place + kEntrySize + nameSize, extraSize), entry, name);
    name = nameToUtf8(name, OldEncoding::kCp437);
    if (!name.contains('/')) name.replace('\\', '/');  // some programs of Windows do not keep to the rules
    if (!add(name, entry)) return {};
    place += kEntrySize + nameSize + extraSize + commentSize;
  }
  return {};
}

}  // namespace peek
