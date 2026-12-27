#pragma once

#include <QByteArray>
#include <QString>

namespace peek {

// Bytes as hex and text, 16 per line. One text per color, which are drawn on top of each other: in each of
// them, everything that has another color is a space.
struct HexDump {
  QString offsets;
  QString printable;
  QString zero;
  QString other;

  static HexDump make(const QByteArray& bytes);
};

}  // namespace peek
