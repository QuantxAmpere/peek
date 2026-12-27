#pragma once

#include <QByteArrayView>
#include <QString>
#include <vector>

#include "blocks/Ink.hpp"
#include "text/Highlighter.hpp"

namespace peek {

// A line as it is shown: tabs are spaces, and what cannot be seen is a sign that can.
struct LineText {
  static constexpr int kMost = 20'000;  // characters

  QString text;
  std::vector<TextSpan> spans;
};

// A line of something that is no text, the way vim shows it: ^@ for a zero, <ff> for what is not UTF-8.
LineText showBytes(QByteArrayView line);

LineText showLine(QByteArrayView line, const std::vector<ByteSpan>& spans);

}  // namespace peek
