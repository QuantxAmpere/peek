#include "text/LineText.hpp"

#include <algorithm>

namespace peek {
namespace {

constexpr int kTab = 4;

// How many bytes the character has that begins with this one.
int lengthOf(unsigned char first) {
  if (first < 0x80) return 1;
  if (first < 0xE0) return 2;
  return first < 0xF0 ? 3 : 4;
}

}  // namespace

LineText showLine(QByteArrayView line, const std::vector<ByteSpan>& spans) {
  LineText shown;
  const bool isPlain = std::ranges::all_of(line.first(std::min<qsizetype>(line.size(), LineText::kMost)),
                                           [](char each) { return each >= ' ' && each < 0x7f; });
  if (isPlain) {
    shown.text = QString::fromLatin1(line.first(std::min<qsizetype>(line.size(), LineText::kMost)));
    shown.spans.reserve(spans.size());
    for (const ByteSpan& span : spans)
      shown.spans.push_back({.start = span.start, .length = span.length, .style = span.style});
    return shown;
  }
  auto span = spans.begin();
  int spanStart = 0;
  int column = 0;  // characters of two halves count once
  for (qsizetype at = 0; at <= line.size();) {
    const int length = static_cast<int>(shown.text.size());
    if (span != spans.end() && at >= span->start + span->length) {
      shown.spans.push_back({.start = spanStart, .length = length - spanStart, .style = span->style});
      ++span;
    }
    if (span != spans.end() && at <= span->start) spanStart = length;
    if (at == line.size() || length >= LineText::kMost) break;
    const auto first = static_cast<unsigned char>(line[at]);
    const qsizetype bytes = std::min<qsizetype>(lengthOf(first), line.size() - at);
    if (first == '\t') {
      const int width = kTab - (column % kTab);
      shown.text.append(QString(width, u' '));
      column += width;
    } else if (first < ' ' || first == 0x7f) {
      // The pictures of control characters are in the same order as the characters.
      shown.text.append(first == 0x7f ? QChar(0x2421) : QChar(0x2400 + first));
      ++column;
    } else {
      shown.text.append(QString::fromUtf8(line.sliced(at, bytes)));
      ++column;
    }
    at += bytes;
  }
  return shown;
}

LineText showBytes(QByteArrayView line) {
  // In colors, because a text may have a ^ or a < itself.
  constexpr TextStyle kZero{.ink = codeInk(8)};
  constexpr TextStyle kByte{.ink = codeInk(4)};
  LineText shown;
  const auto spell = [&shown](const QString& name, const TextStyle& style) {
    const int start = static_cast<int>(shown.text.size());
    const int length = static_cast<int>(name.size());
    shown.text += name;
    if (!shown.spans.empty() && shown.spans.back().style == style &&
        shown.spans.back().start + shown.spans.back().length == start) {
      shown.spans.back().length += length;
    } else {
      shown.spans.push_back({.start = start, .length = length, .style = style});
    }
  };
  for (qsizetype at = 0; at < line.size() && shown.text.size() < LineText::kMost;) {
    const auto first = static_cast<unsigned char>(line[at]);
    if (first < 0x80) {
      ++at;
      if (first == '\t') {
        shown.text.append(QString(kTab - (shown.text.size() % kTab), u' '));
      } else if (first < ' ' || first == 0x7f) {
        // ^@ is a zero, ^A a one, and ^? comes before all of them.
        spell(QString(u'^') + QChar(first ^ 0x40U), first == 0 ? kZero : kByte);
      } else {
        shown.text.append(QLatin1Char(static_cast<char>(first)));
      }
      continue;
    }
    const qsizetype bytes = std::min<qsizetype>(lengthOf(first), line.size() - at);
    const QByteArrayView character = line.sliced(at, bytes);
    const bool isControl = first == 0xC2 && bytes == 2 && static_cast<unsigned char>(character[1]) < 0xA0;
    if (bytes > 1 && !isControl && QUtf8StringView(character).isValidUtf8()) {
      shown.text.append(QString::fromUtf8(character));
      at += bytes;
    } else {
      spell(u'<' + QString::number(first, 16) + u'>', kByte);
      ++at;
    }
  }
  return shown;
}

}  // namespace peek
