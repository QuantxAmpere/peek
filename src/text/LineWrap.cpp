#include "text/LineWrap.hpp"

#include <QChar>
#include <algorithm>

#include "text/LineText.hpp"

namespace peek {
namespace {

constexpr qint64 kPerTab = 4;           // columns, at most
constexpr qint64 kPerByte = 4;          // of something that is no text: <ff>
constexpr qint64 kLinesPerLook = 1024;  // between two looks at whether anybody still wants it

// Signs of Chinese, Japanese and Korean, and pictures, are as wide as two letters.
int columnsOf(char32_t sign) {
  if (sign < 0x1100) return QChar::isMark(sign) ? 0 : 1;
  const bool isWide = sign <= 0x115F || (sign >= 0x2E80 && sign <= 0xA4CF) ||
                      (sign >= 0xAC00 && sign <= 0xD7A3) || (sign >= 0xF900 && sign <= 0xFAFF) ||
                      (sign >= 0xFE30 && sign <= 0xFE6F) || (sign >= 0xFF00 && sign <= 0xFF60) ||
                      (sign >= 0x1F300 && sign <= 0x1FAFF) || (sign >= 0x20000 && sign <= 0x3FFFD);
  return isWide ? 2 : 1;
}

// Whether the line fits for sure, without looking at every sign of it.
bool fits(QByteArrayView line, bool isBinary, int columns) {
  if (isBinary) return line.size() * kPerByte <= columns;
  if (line.size() > columns) return false;
  if (line.size() * kPerTab <= columns) return true;
  return line.size() + (std::ranges::count(line, '\t') * (kPerTab - 1)) <= columns;
}

}  // namespace

WrappedLine wrapLine(QStringView line, int columns) {
  WrappedLine wrapped{.starts = {0}, .indent = 0};
  const auto* text = std::ranges::find_if(line, [](QChar c) { return c != u' '; });
  wrapped.indent = static_cast<int>(std::min<qsizetype>(text - line.begin(), columns / 2));

  int used = 0;
  qsizetype afterSpace = 0;  // where the last word of this part begins; 0: there is none
  int usedAfterSpace = 0;
  for (qsizetype i = 0; i < line.size();) {
    const bool isPair = line[i].isHighSurrogate() && i + 1 < line.size();
    const char32_t sign = isPair ? QChar::surrogateToUcs4(line[i], line[i + 1]) : line[i].unicode();
    const int width = columnsOf(sign);
    // A space at the end may stick out, because nobody sees it.
    if (used + width > columns && sign != U' ') {
      const bool isBetweenWords = afterSpace > wrapped.starts.back();
      wrapped.starts.push_back(static_cast<int>(isBetweenWords ? afterSpace : i));
      used = wrapped.indent + (isBetweenWords ? used - usedAfterSpace : 0);
      afterSpace = 0;
      // The word can still be too long, with the indent in front of it.
      if (used + width > columns) {
        wrapped.starts.push_back(static_cast<int>(i));
        used = wrapped.indent;
      }
    }
    used += width;
    i += isPair ? 2 : 1;
    if (sign == U' ' && line.begin() + i > text) {
      afterSpace = i;
      usedAfterSpace = used;
    }
  }
  return wrapped;
}

LineRows::LineRows(const TextFile& file, int columns, const std::stop_token& stop) : columns_(columns) {
  static const std::vector<ByteSpan> kNoColors;
  before_.reserve(static_cast<std::size_t>(file.lineCount()) + 1);
  std::uint32_t rows = 0;
  for (qint64 i = 0; i < file.lineCount(); ++i) {
    if (i % kLinesPerLook == 0 && stop.stop_requested()) return;
    before_.push_back(rows);
    const QByteArrayView line = file.line(i);
    if (fits(line, file.isBinary(), columns)) {
      ++rows;
      continue;
    }
    const LineText shown = file.isBinary() ? showBytes(line) : showLine(line, kNoColors);
    rows += static_cast<std::uint32_t>(wrapLine(shown.text, columns).starts.size());
  }
  before_.push_back(rows);
}

qint64 LineRows::lineOf(qint64 row) const {
  if (before_.empty()) return row;
  const auto next = std::ranges::upper_bound(before_, row);
  return std::max<qint64>(0, next - before_.begin() - 1);
}

qint64 LineRows::rowOf(qint64 line) const {
  if (before_.empty()) return line;
  return before_[static_cast<std::size_t>(std::clamp<qint64>(line, 0, std::ssize(before_) - 1))];
}

}  // namespace peek
