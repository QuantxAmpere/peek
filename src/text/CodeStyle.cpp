#include "text/CodeStyle.hpp"

#include <map>
#include <string>
#include <string_view>

namespace peek {

std::optional<TextStyle> styleOfCapture(QByteArrayView name) {
  static const std::map<std::string_view, TextStyle> kStyles = {
      {"comment", {.ink = codeInk(8), .isItalic = true}},
      {"string", {.ink = codeInk(2)}},
      {"character", {.ink = codeInk(2)}},
      {"string.escape", {.ink = codeInk(14)}},
      {"string.special", {.ink = codeInk(14)}},
      {"string.regexp", {.ink = codeInk(14)}},
      {"number", {.ink = codeInk(5)}},
      {"boolean", {.ink = codeInk(5)}},
      {"constant", {.ink = codeInk(5)}},
      {"keyword", {.ink = codeInk(1)}},
      {"function", {.ink = codeInk(4)}},
      {"constructor", {.ink = codeInk(4)}},
      {"type", {.ink = codeInk(3)}},
      {"module", {.ink = codeInk(3)}},
      {"attribute", {.ink = codeInk(3)}},
      {"property", {.ink = codeInk(6)}},
      {"variable.member", {.ink = codeInk(6)}},
      {"tag.attribute", {.ink = codeInk(6)}},
      {"variable.builtin", {.ink = codeInk(13)}},
      {"variable.parameter", {.ink = codeInk(13)}},
      {"label", {.ink = codeInk(13)}},
      {"tag", {.ink = codeInk(9)}},
      {"keyword.directive", {.ink = codeInk(9)}},
      {"keyword.import", {.ink = codeInk(9)}},
      {"markup.heading", {.ink = codeInk(4), .isBold = true}},
      {"markup.strong", {.ink = Ink::kCodeText, .isBold = true}},
      {"markup.italic", {.ink = Ink::kCodeText, .isItalic = true}},
      {"markup.link", {.ink = codeInk(12)}},
      {"markup.raw", {.ink = codeInk(2)}},
      {"diff.plus", {.ink = codeInk(2)}},
      {"diff.minus", {.ink = codeInk(1)}},
      {"diff.delta", {.ink = codeInk(3)}},
      {"operator", {.ink = Ink::kCodeText}},
      {"punctuation", {.ink = Ink::kCodeText}},
      {"variable", {.ink = Ink::kCodeText}},
  };
  std::string_view left(name.data(), static_cast<std::size_t>(name.size()));
  while (!left.empty()) {
    if (const auto style = kStyles.find(left); style != kStyles.end()) return style->second;
    const std::size_t dot = left.rfind('.');
    if (dot == std::string_view::npos) break;
    left = left.substr(0, dot);
  }
  return std::nullopt;
}

}  // namespace peek
