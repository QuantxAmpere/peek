#include "viewers/other/HexDump.hpp"

#include <algorithm>

namespace peek {
namespace {

constexpr qsizetype kPerLine = 16;
constexpr qsizetype kTextColumn =
    kPerLine * 3 + 2;  // after "00 " for each byte, and a gap in the middle and at the end
constexpr qsizetype kLineLength = kTextColumn + kPerLine;

}  // namespace

HexDump HexDump::make(const QByteArray& bytes) {
  HexDump dump;
  for (qsizetype start = 0; start < bytes.size(); start += kPerLine) {
    const qsizetype count = std::min(kPerLine, bytes.size() - start);
    QString printable(kLineLength, u' ');
    QString zero = printable;
    QString other = printable;
    for (qsizetype i = 0; i < count; ++i) {
      const auto byte = static_cast<uchar>(bytes.at(start + i));
      const bool isPrintable = byte >= 0x20 && byte < 0x7f;
      QString& visible = isPrintable ? printable : other;
      QString& layer = byte == 0 ? zero : visible;
      const QString hex = QString::number(byte, 16).rightJustified(2, u'0');
      const qsizetype column = i * 3 + (i >= kPerLine / 2 ? 1 : 0);
      layer[column] = hex.at(0);
      layer[column + 1] = hex.at(1);
      layer[kTextColumn + i] = isPrintable ? QChar(QLatin1Char(static_cast<char>(byte))) : QChar(u'·');
    }
    const QChar end = u'\n';
    dump.offsets += QString::number(start, 16).rightJustified(4, u'0') + end;
    dump.printable += printable + end;
    dump.zero += zero + end;
    dump.other += other + end;
  }
  for (QString* text : {&dump.offsets, &dump.printable, &dump.zero, &dump.other})
    text->chop(1);
  return dump;
}

}  // namespace peek
