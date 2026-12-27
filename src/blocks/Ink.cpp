#include "blocks/Ink.hpp"

namespace peek {

QColor inkColor(Ink ink, const Palette& palette) {
  switch (ink) {
    case Ink::kText:
      return palette.text;
    case Ink::kTextDim:
      return palette.textDim;
    case Ink::kAccent:
      return palette.accent;
    case Ink::kError:
      return palette.error;
    case Ink::kWarning:
      return palette.warning;
    case Ink::kSuccess:
      return palette.success;
    case Ink::kCodeText:
      return palette.codeText;
    default:  // one of the 16 of the terminal
      break;
  }
  return palette.code[static_cast<std::size_t>(ink) - static_cast<std::size_t>(Ink::kCode0)];
}

}  // namespace peek
