#include "text/TextFile.hpp"

#include <QFile>
#include <QStringDecoder>
#include <algorithm>
#include <array>
#include <cstring>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr qint64 kFirst = qint64{256} * 1024;
constexpr qint64 kPiece = qint64{8} * 1024 * 1024;
constexpr qint64 kRoom = 16;  // for those who want to put something behind the text
constexpr qint64 kLooksBinary = qint64{8} * 1024;
// Bytes may go on for a long time without a line break. This many can be shown in a line, whatever they are.
constexpr qint64 kLongestOfBytes = 4096;

// What Windows-1252 has where Latin-1 has control characters.
constexpr std::array<char16_t, 32> kWindows = {
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
    0x2039, 0x0152, 0x008D, 0x017D, 0x008F, 0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
    0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};

bool hasUtf16Mark(QByteArrayView bytes) {
  return bytes.startsWith("\xff\xfe") || bytes.startsWith("\xfe\xff");
}

// Up to the end of a line, or of a character if there is no line break.
qsizetype wholeLines(QByteArrayView bytes) {
  const qsizetype end = bytes.lastIndexOf('\n');
  if (end >= 0) return end + 1;
  qsizetype size = bytes.size();
  while (size > 0 && (static_cast<unsigned char>(bytes[size - 1]) & 0xC0U) == 0x80U)
    --size;
  return std::max<qsizetype>(0, size - 1);
}

}  // namespace

TextFile::TextFile(QByteArray utf8, QString encoding, bool isCut, Content content)
    : data_(std::move(utf8)), encoding_(std::move(encoding)), isCut_(isCut), content_(content) {
  const char* const begin = data_.constData();
  const char* const end = begin + data_.size();
  starts_.reserve(static_cast<std::size_t>((data_.size() / 40) + 1));
  const char* at = begin;
  while (at < end) {
    starts_.push_back(static_cast<std::uint32_t>(at - begin));
    const auto* next = static_cast<const char*>(std::memchr(at, '\n', static_cast<std::size_t>(end - at)));
    const char* stop = next == nullptr ? end : next;
    const bool isTooLong = isBinary() && stop - at > kLongestOfBytes;
    if (isTooLong) stop = at + kLongestOfBytes;
    longest_ = std::max<qint64>(longest_, stop - at);
    at = isTooLong ? stop : stop + 1;
  }
  if (starts_.empty()) starts_.push_back(0);
}

QByteArrayView TextFile::line(qint64 index) const {
  const qint64 from = lineStart(index);
  qint64 to = index + 1 < lineCount() ? lineStart(index + 1) : data_.size();
  if (to > from && data_[to - 1] == '\n') --to;
  if (to > from && data_[to - 1] == '\r' && !isBinary()) --to;
  return QByteArrayView(data_).sliced(from, to - from);
}

qint64 TextFile::lineAt(qint64 position) const {
  const auto after =
      std::ranges::upper_bound(starts_, static_cast<std::uint32_t>(std::max<qint64>(0, position)));
  return std::max<qint64>(0, (after - starts_.begin()) - 1);
}

QByteArray toUtf8(QByteArray bytes, QString& encoding) {
  if (hasUtf16Mark(bytes)) {
    encoding = u"UTF-16"_s;
    QStringDecoder decode(QStringDecoder::Utf16);
    return QString(decode(bytes)).toUtf8();
  }
  if (bytes.startsWith("\xef\xbb\xbf")) bytes.remove(0, 3);
  if (QUtf8StringView(bytes).isValidUtf8()) return bytes;
  encoding = u"Windows-1252"_s;
  QString text = QString::fromLatin1(bytes);
  for (QChar& character : text) {
    const char16_t code = character.unicode();
    if (code >= 0x80 && code < 0xA0) character = QChar(kWindows[code - 0x80U]);
  }
  return text.toUtf8();
}

Result<std::shared_ptr<const TextFile>> loadText(
    const TextRequest& request, const std::stop_token& stop,
    const std::function<void(std::shared_ptr<const TextFile>)>& publish) {
  const auto index = [](RawText text) {
    const auto content = text.isBinary ? TextFile::Content::kBytes : TextFile::Content::kText;
    return std::make_shared<const TextFile>(std::move(text.utf8), std::move(text.encoding), text.isCut,
                                            content);
  };
  return readText(request, stop, [&](RawText beginning) { publish(index(std::move(beginning))); })
      .transform(index);
}

Result<RawText> readText(const TextRequest& request, const std::stop_token& stop,
                         const std::function<void(RawText)>& publish) {
  QFile file(QFile::decodeName(request.path));
  if (!file.open(QIODevice::ReadOnly)) return std::unexpected(Error::fromErrno(errno));
  QByteArray bytes = file.read(std::min(kFirst, request.most));
  const bool isBinary =
      !hasUtf16Mark(bytes) && bytes.first(std::min(kLooksBinary, bytes.size())).contains('\0');
  if (isBinary && !request.takesBytes) {
    return std::unexpected(
        Error{.kind = Error::Kind::kBroken, .detail = u"It has bytes that no text has."_s});
  }
  const qint64 size = std::min(request.most, std::max(file.size(), bytes.size()));
  QString encoding;
  if (size > bytes.size()) {
    QByteArray head = bytes;
    head.truncate(hasUtf16Mark(bytes) ? bytes.size() & ~qsizetype{1} : wholeLines(bytes));
    if (!isBinary) head = toUtf8(std::move(head), encoding);
    publish({.utf8 = std::move(head), .encoding = encoding, .isCut = true, .isBinary = isBinary});
  }
  bytes.reserve(size + kRoom);
  while (bytes.size() < size && !stop.stop_requested()) {
    const QByteArray piece = file.read(std::min(kPiece, size - bytes.size()));
    if (piece.isEmpty()) break;
    bytes += piece;
  }
  const bool isCut = !file.atEnd();
  if (isCut && !hasUtf16Mark(bytes)) bytes.truncate(wholeLines(bytes));
  encoding.clear();
  if (!isBinary) bytes = toUtf8(std::move(bytes), encoding);
  return RawText{.utf8 = std::move(bytes), .encoding = encoding, .isCut = isCut, .isBinary = isBinary};
}

}  // namespace peek
