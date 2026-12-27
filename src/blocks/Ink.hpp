#pragma once

#include <QColor>
#include <cstdint>
#include <vector>

#include "theme/Palette.hpp"

namespace peek {

// The colors that text can have. Which color that is depends on the theme and gets decided when it is drawn.
enum class Ink : std::uint8_t {
  kText,
  kTextDim,
  kAccent,
  kError,
  kWarning,
  kSuccess,
  kCodeText,
  kCode0,  // the 16 colors of the terminal follow each other
  kCode1,
  kCode2,
  kCode3,
  kCode4,
  kCode5,
  kCode6,
  kCode7,
  kCode8,
  kCode9,
  kCode10,
  kCode11,
  kCode12,
  kCode13,
  kCode14,
  kCode15,
};

constexpr Ink codeInk(int index) {
  return static_cast<Ink>(static_cast<int>(Ink::kCode0) + index);
}

QColor inkColor(Ink ink, const Palette& palette);

struct TextStyle {
  Ink ink = Ink::kText;
  bool isBold = false;
  bool isItalic = false;
  bool isUnderlined = false;

  bool operator==(const TextStyle&) const = default;
};

// A piece of a text with a style of its own. Counts in characters of the text it belongs to.
struct TextSpan {
  int start = 0;
  int length = 0;
  TextStyle style;

  bool operator==(const TextSpan&) const = default;
};

}  // namespace peek
