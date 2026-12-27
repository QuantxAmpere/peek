#include "theme/Palette.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace peek;
using Qt::StringLiterals::operator""_s;

TEST_CASE("The colors of the theme are used as they are") {
  // Hard to read on purpose.
  const Palette::Desktop desktop = {.window = QColor(0x808080),
                                    .windowText = QColor(0x7a7a7a),
                                    .highlight = QColor(0x3584e4),
                                    .highlightedText = QColor(0x3080e0)};
  const KittyColors kitty = KittyColors::gruvbox(true);
  const SchemeColors scheme = {.background = QColor(0x83827e),
                               .inactive = QColor(0x818181),
                               .negative = QColor(0x828282),
                               .neutral = QColor(0x838383),
                               .positive = QColor(0x848484)};
  const Palette palette = Palette::make(desktop, kitty, scheme);
  CHECK(palette.background == scheme.background);
  CHECK(palette.text == desktop.windowText);
  CHECK(palette.accent == desktop.highlight);
  CHECK(palette.onAccent == desktop.highlightedText);
  CHECK(palette.textDim == scheme.inactive);
  CHECK(palette.error == scheme.negative);
  CHECK(palette.warning == scheme.neutral);
  CHECK(palette.success == scheme.positive);
  CHECK(palette.codeBackground == kitty.background);
  CHECK(palette.code == kitty.colors);
}

TEST_CASE("Without a color scheme the messages have the colors of kitty") {
  const KittyColors kitty = KittyColors::gruvbox(true);
  CHECK(Palette::make({}, kitty, std::nullopt).error == kitty.colors[1]);
}

TEST_CASE("A scheme for another background is left alone") {
  const KittyColors kitty = KittyColors::gruvbox(true);
  const Palette::Desktop desktop = {.window = QColor(Qt::white),
                                    .windowText = QColor(Qt::black),
                                    .highlight = QColor(Qt::blue),
                                    .highlightedText = QColor(Qt::white)};
  const SchemeColors dark = {.background = QColor(0x282828),
                             .inactive = QColor(0xa89984),
                             .negative = QColor(0xfb4934),
                             .neutral = QColor(0xfe8019),
                             .positive = QColor(0xb8bb26)};
  CHECK(Palette::make(desktop, kitty, dark) == Palette::make(desktop, kitty, std::nullopt));
}

TEST_CASE("The colors of a KDE scheme are those for windows") {
  QByteArray text =
      "[Colors:Button]\nForegroundNegative=1,2,3\n[Colors:Window]\nBackgroundNormal=224,234,"
      "240\nForegroundInactive=67,87,99\n"
      "ForegroundNegative=154,48,42\nForegroundNeutral=138,71,18\n";
  CHECK_FALSE(SchemeColors::parse(text));
  text += "ForegroundPositive=37,97,63\n\n[General]\nName=themez\n";
  const auto colors = SchemeColors::parse(text);
  REQUIRE(colors);
  CHECK(colors->inactive == QColor(67, 87, 99));
  CHECK(colors->negative == QColor(154, 48, 42));
  CHECK(colors->positive == QColor(37, 97, 63));
}

TEST_CASE("The configuration of kitty is read") {
  QByteArray text =
      "# comment\nforeground   #e8e2d0\nbackground #16222b\n"
      "font_family family='MartianMono Nerd Font Mono' style='Condensed Regular'\n";
  CHECK_FALSE(KittyColors::parse(text));
  for (int i = 0; i < 16; ++i)
    text += "color" + QByteArray::number(i) + " #0000" + QByteArray::number(10 + i) + '\n';
  const auto colors = KittyColors::parse(text);
  REQUIRE(colors);
  CHECK(colors->foreground == QColor(0xe8e2d0));
  CHECK(colors->colors[15] == QColor(0x000025));
  CHECK(colors->fontFamily == u"MartianMono Nerd Font Mono"_s);
  CHECK(colors->fontStyle == u"Condensed Regular"_s);
}
