#include "viewers/csv/CsvFile.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <utility>

namespace peek {
namespace {

constexpr std::size_t kRowsToGuess = 50;
constexpr qsizetype kBytesToGuess = qsizetype{256} * 1024;

// Where the row after this one begins. Line breaks between quotes belong to the row.
qsizetype skipRow(QByteArrayView text, qsizetype from) {
  bool isQuoted = false;
  while (from < text.size()) {
    const char* const at = text.data() + from;
    const auto left = static_cast<std::size_t>(text.size() - from);
    if (!isQuoted) {
      const auto* end = static_cast<const char*>(std::memchr(at, '\n', left));
      const auto length = end == nullptr ? left : static_cast<std::size_t>(end - at);
      const auto* quote = static_cast<const char*>(std::memchr(at, '"', length));
      if (quote == nullptr) return end == nullptr ? text.size() : (end - text.data()) + 1;
      from = (quote - text.data()) + 1;
    } else {
      const auto* quote = static_cast<const char*>(std::memchr(at, '"', left));
      if (quote == nullptr) return text.size();
      from = (quote - text.data()) + 1;
    }
    isQuoted = !isQuoted;
  }
  return text.size();
}

CsvFile::Row split(QByteArrayView line, char separator) {
  CsvFile::Row cells;
  while (line.endsWith('\n') || line.endsWith('\r'))
    line.chop(1);
  qsizetype at = 0;
  while (true) {
    const qsizetype start = at;
    if (at < line.size() && line[at] == '"') {
      QByteArray cell;
      ++at;
      while (at < line.size()) {
        const qsizetype quote = line.indexOf('"', at);
        if (quote < 0) {
          cell += line.sliced(at);
          at = line.size();
        } else if (quote + 1 < line.size() && line[quote + 1] == '"') {
          cell += line.sliced(at, quote + 1 - at);
          at = quote + 2;
        } else {
          cell += line.sliced(at, quote - at);
          at = quote + 1;
          break;
        }
      }
      // What stands behind the quotes is an error of the file, but better shown than lost.
      const qsizetype next = line.indexOf(separator, at);
      const qsizetype end = next < 0 ? line.size() : next;
      cell += line.sliced(at, end - at);
      cells.push_back(QString::fromUtf8(cell));
      at = end;
    } else {
      const qsizetype next = line.indexOf(separator, at);
      at = next < 0 ? line.size() : next;
      cells.push_back(QString::fromUtf8(line.sliced(start, at - start)));
    }
    if (at >= line.size()) return cells;
    ++at;
  }
}

std::vector<QByteArrayView> firstRows(QByteArrayView text) {
  std::vector<QByteArrayView> rows;
  text = text.first(std::min(text.size(), kBytesToGuess));
  for (qsizetype at = 0; at < text.size() && rows.size() < kRowsToGuess;) {
    const qsizetype next = skipRow(text, at);
    if (const QByteArrayView row = text.sliced(at, next - at); !row.trimmed().isEmpty()) rows.push_back(row);
    at = next;
  }
  return rows;
}

}  // namespace

bool CsvFile::isNumber(QStringView text) {
  text = text.trimmed();
  if (text.endsWith(u'%')) text = text.chopped(1).trimmed();
  if (text.startsWith(u'+') || text.startsWith(u'-') || text.startsWith(u'\u2212')) text = text.sliced(1);
  bool hasDigit = false;
  bool hasExponent = false;
  for (qsizetype i = 0; i < text.size(); ++i) {
    const QChar each = text[i];
    if (each >= u'0' && each <= u'9') {
      hasDigit = true;
    } else if ((each == u'e' || each == u'E') && hasDigit && !hasExponent && i + 1 < text.size()) {
      hasExponent = true;
      if (text[i + 1] == u'+' || text[i + 1] == u'-') ++i;
    } else if (each != u'.' && each != u',' && each != u'\'' && each != u'\u202f' && each != u'\u00a0') {
      return false;
    }
  }
  return hasDigit;
}

CsvFile::Format CsvFile::guess(QByteArrayView text) {
  const auto rows = firstRows(text);
  Format format;
  std::size_t best = 0;
  std::size_t bestColumns = 1;
  for (const char separator : {',', ';', '\t', '|'}) {
    std::map<std::size_t, std::size_t> counts;
    for (const QByteArrayView row : rows)
      ++counts[split(row, separator).size()];
    for (const auto& [columns, count] : counts) {
      if (columns > 1 && std::pair(count, columns) > std::pair(best, bestColumns)) {
        best = count;
        bestColumns = columns;
        format.separator = separator;
      }
    }
  }
  if (rows.size() > 1) {
    const Row first = split(rows.front(), format.separator);
    format.hasHeader = std::ranges::none_of(
        first, [](const QString& cell) { return cell.trimmed().isEmpty() || isNumber(cell); });
  }
  return format;
}

std::shared_ptr<const CsvFile> CsvFile::index(RawText text, const Format& format,
                                              const std::stop_token& stop) {
  auto file = std::make_shared<CsvFile>();
  file->text_ = std::move(text);
  file->format_ = format;
  const QByteArrayView bytes = file->text_.utf8;
  for (qsizetype at = 0; at < bytes.size(); ++file->count_) {
    if (file->count_ % kStep == 0) {
      if (stop.stop_requested()) return nullptr;
      file->starts_.push_back(static_cast<std::uint32_t>(at));
    }
    at = skipRow(bytes, at);
  }
  return file;
}

CsvFile::Row CsvFile::parse(qint64 index) const {
  if (index < 0 || index >= count_) return {};
  const QByteArrayView bytes = text_.utf8;
  qsizetype at = starts_[static_cast<std::size_t>(index / kStep)];
  for (qint64 i = 0; i < index % kStep; ++i)
    at = skipRow(bytes, at);
  return split(bytes.sliced(at, skipRow(bytes, at) - at), format_.separator);
}

}  // namespace peek
