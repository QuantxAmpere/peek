#include "theme/Palette.hpp"

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>

using namespace peek;
using Qt::StringLiterals::operator""_s;

TEST_CASE("The colors of the theme are used as they are") {
  // Hard to read on purpose.
  const Palette::Desktop desktop = {.window = QColor(0x808080), .windowText = QColor(0x7a7a7a), .highlight = QColor(0x3584e4), .highlightedText = QColor(0x3080e0)};
  const KittyColors kitty = KittyColors::gruvbox(true);
  const SchemeColors scheme = {.background = QColor(0x83827e), .inactive = QColor(0x818181), .negative = QColor(0x828282), .neutral = QColor(0x838383), .positive = QColor(0x848484), .link = QColor(0x858585)};
  const Palette palette = Palette::make(desktop, kitty, scheme);
  CHECK(palette.background == scheme.background);
  CHECK(palette.text == desktop.windowText);
  CHECK(palette.accent == desktop.highlight);
  CHECK(palette.onAccent == desktop.highlightedText);
  CHECK(palette.textDim == scheme.inactive);
  CHECK(palette.error == scheme.negative);
  CHECK(palette.warning == scheme.neutral);
  CHECK(palette.success == scheme.positive);
  CHECK(palette.link == scheme.link);
  CHECK(palette.codeBackground == kitty.background);
  CHECK(palette.code == kitty.colors);
}

TEST_CASE("Text that lets the background through looks the same before and after a fade") {
  const Palette::Desktop desktop = {.window = QColor(0xfbf1c7), .windowText = QColor(29, 32, 33, 222), .highlight = QColor(0x45707a), .highlightedText = QColor(0xfbf1c7)};
  const Palette palette = Palette::make(desktop, KittyColors::gruvbox(false), std::nullopt);
  CHECK(palette.text == QColor(58, 59, 54));
  CHECK(Palette::mix({}, palette, 1) == palette);
}

TEST_CASE("Text has the contrast that the theme tells kitty to keep") {
  KittyColors paper = KittyColors::gruvbox(false);
  paper.background = QColor(0xd3cdbc);
  paper.foreground = QColor(0x1b1916);
  paper.colors[3] = QColor(0xf7e473);  // yellow like a marker
  paper.colors[4] = QColor(0x1a4683);
  paper.minimumContrast = 5;
  const Palette palette = Palette::make({}, paper, std::nullopt);
  CHECK(palette.codeBackground == paper.background);
  CHECK(palette.codeText == paper.foreground);
  CHECK(palette.code[4] == paper.colors[4]);
  CHECK(palette.code[3].lightnessF() < 0.3F);
  CHECK(std::abs(palette.code[3].hslHue() - paper.colors[3].hslHue()) <= 3);
  CHECK(palette.warning == palette.code[3]);
  CHECK(readableOn(Qt::black, QColor(0x202020), 21) == QColor(Qt::white));
  CHECK(readableOn(Qt::black, Qt::black, 21) == QColor(Qt::black));
}

TEST_CASE("Without a color scheme the messages have the colors of kitty") {
  const KittyColors kitty = KittyColors::gruvbox(true);
  CHECK(Palette::make({}, kitty, std::nullopt).error == kitty.colors[1]);
}

TEST_CASE("A scheme for another background is left alone") {
  const KittyColors kitty = KittyColors::gruvbox(true);
  const Palette::Desktop desktop = {.window = QColor(Qt::white), .windowText = QColor(Qt::black), .highlight = QColor(Qt::blue), .highlightedText = QColor(Qt::white)};
  const SchemeColors dark = {.background = QColor(0x282828), .inactive = QColor(0xa89984), .negative = QColor(0xfb4934), .neutral = QColor(0xfe8019), .positive = QColor(0xb8bb26), .link = QColor(0x83a598)};
  CHECK(Palette::make(desktop, kitty, dark) == Palette::make(desktop, kitty, std::nullopt));
}

TEST_CASE("The colors of a KDE scheme are those for windows") {
  QByteArray text =
      "[Colors:Button]\nForegroundNegative=1,2,3\n[Colors:Window]\nBackgroundNormal=224,234,"
      "240\nForegroundInactive=67,87,99\n"
      "ForegroundNegative=154,48,42\nForegroundNeutral=138,71,18\n";
  CHECK_FALSE(SchemeColors::parse(text));
  text += "ForegroundPositive=37,97,63\n\n[General]\nName=themez\n";
  CHECK_FALSE(SchemeColors::parse(text)->link.isValid());
  text.replace("[General]", "ForegroundLink=31,98,136\n[General]");
  const auto colors = SchemeColors::parse(text);
  REQUIRE(colors);
  CHECK(colors->inactive == QColor(67, 87, 99));
  CHECK(colors->negative == QColor(154, 48, 42));
  CHECK(colors->positive == QColor(37, 97, 63));
  CHECK(colors->link == QColor(31, 98, 136));
}

TEST_CASE("The configuration of kitty is read") {
  QByteArray text =
      "# comment\nforeground   #e8e2d0\nbackground #16222b\n"
      "font_family family='MartianMono Nerd Font Mono' style='Condensed Regular'\n"
      "text_fg_override_threshold 5.0 ratio\n";
  CHECK_FALSE(KittyColors::parse(text));
  for (int i = 0; i < 16; ++i)
    text += "color" + QByteArray::number(i) + " #0000" + QByteArray::number(10 + i) + '\n';
  const auto colors = KittyColors::parse(text);
  REQUIRE(colors);
  CHECK(colors->foreground == QColor(0xe8e2d0));
  CHECK(colors->minimumContrast == 5);
  CHECK(colors->colors[15] == QColor(0x000025));
  CHECK(colors->fontFamily == u"MartianMono Nerd Font Mono"_s);
  CHECK(colors->fontStyle == u"Condensed Regular"_s);
}
