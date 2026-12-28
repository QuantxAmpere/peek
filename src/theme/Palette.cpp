#include "theme/Palette.hpp"

#include <QByteArray>
#include <QList>
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;

bool isAlmost(const QColor& first, const QColor& second) {
  constexpr int kMost = 16;
  return std::abs(first.red() - second.red()) <= kMost && std::abs(first.green() - second.green()) <= kMost && std::abs(first.blue() - second.blue()) <= kMost;
}

// A theme may have text that lets its background through a little. Mixing colors would lose that.
QColor solid(const QColor& color, const QColor& background) {
  return mixColors(background, color, static_cast<double>(color.alphaF()));
}

double linear(float value) {
  const auto channel = static_cast<double>(value);
  return channel <= 0.04045 ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
}

// The contrast of the accessibility guidelines of the web, from 1 to 21.
double contrast(const QColor& first, const QColor& second) {
  const auto luminance = [](const QColor& color) { return (0.2126 * linear(color.redF())) + (0.7152 * linear(color.greenF())) + (0.0722 * linear(color.blueF())); };
  const auto [darker, lighter] = std::minmax({luminance(first), luminance(second)});
  return (lighter + 0.05) / (darker + 0.05);
}

// The value of key='value' in a line of kitty's configuration.
QString quoted(const QString& line, QLatin1StringView key) {
  const qsizetype start = line.indexOf(key + "='"_L1);
  if (start < 0) return {};
  const qsizetype from = start + key.size() + 2;
  return line.mid(from, line.indexOf(u'\'', from) - from);
}

}  // namespace

std::optional<KittyColors> KittyColors::parse(const QByteArray& configuration) {
  KittyColors result;
  for (const QByteArray& bytes : configuration.split('\n')) {
    const QString line = QString::fromUtf8(bytes).simplified();
    const qsizetype space = line.indexOf(u' ');
    if (space < 0 || line.startsWith(u'#')) continue;
    const QString key = line.first(space);
    const QString value = line.sliced(space + 1);
    if (key == "foreground"_L1) result.foreground = QColor::fromString(value);
    if (key == "background"_L1) result.background = QColor::fromString(value);
    if (key == "font_family"_L1) {
      result.fontFamily = quoted(value, "family"_L1);
      result.fontStyle = quoted(value, "style"_L1);
      if (result.fontFamily.isEmpty() && value != "monospace"_L1) result.fontFamily = value;
    }
    // The other form, a percentage, is something else.
    if (key == "text_fg_override_threshold"_L1 && value.endsWith("ratio"_L1)) result.minimumContrast = value.section(u' ', 0, 0).toDouble();
    bool isNumber = false;
    if (!key.startsWith("color"_L1)) continue;
    const int index = QStringView(key).sliced(5).toInt(&isNumber);
    if (isNumber && index >= 0 && index < 16) result.colors.at(static_cast<std::size_t>(index)) = QColor::fromString(value);
  }
  const bool complete = result.foreground.isValid() && result.background.isValid() && std::ranges::all_of(result.colors, &QColor::isValid);
  if (!complete) return std::nullopt;
  return result;
}

KittyColors KittyColors::gruvbox(bool dark) {
  if (dark) {
    return {.foreground = QColor(0xebdbb2),
            .background = QColor(0x282828),
            .colors = {QColor(0x282828), QColor(0xcc241d), QColor(0x98971a), QColor(0xd79921), QColor(0x458588), QColor(0xb16286), QColor(0x689d6a), QColor(0xa89984), QColor(0x928374), QColor(0xfb4934), QColor(0xb8bb26), QColor(0xfabd2f),
                       QColor(0x83a598), QColor(0xd3869b), QColor(0x8ec07c), QColor(0xebdbb2)},
            .fontFamily = {},
            .fontStyle = {},
            .minimumContrast = 0};
  }
  return {.foreground = QColor(0x3c3836),
          .background = QColor(0xfbf1c7),
          .colors = {QColor(0xfbf1c7), QColor(0xcc241d), QColor(0x98971a), QColor(0xd79921), QColor(0x458588), QColor(0xb16286), QColor(0x689d6a), QColor(0x7c6f64), QColor(0x928374), QColor(0x9d0006), QColor(0x79740e), QColor(0xb57614),
                     QColor(0x076678), QColor(0x8f3f71), QColor(0x427b58), QColor(0x3c3836)},
          .fontFamily = {},
          .fontStyle = {},
          .minimumContrast = 0};
}

Palette Palette::make(const Desktop& desktop, const KittyColors& kitty, const std::optional<SchemeColors>& themeScheme) {
  // A theme may give the programs of KDE other colors than those of GTK. Then they do not fit onto this
  // window.
  const bool fits = themeScheme && isAlmost(themeScheme->background, desktop.window);
  const std::optional<SchemeColors> scheme = fits ? themeScheme : std::nullopt;
  Palette result;
  // Qt does not get the color of GTK's windows quite right.
  result.background = scheme ? scheme->background : desktop.window;
  result.text = solid(desktop.windowText, result.background);
  result.surface = mixColors(result.background, result.text, 0.06);
  result.textDim = scheme ? scheme->inactive : mixColors(result.background, result.text, 0.62);
  result.accent = desktop.highlight;
  result.link = scheme && scheme->link.isValid() ? scheme->link : desktop.highlight;
  result.onAccent = solid(desktop.highlightedText, result.accent);
  result.line = mixColors(result.background, result.text, 0.14);
  const auto asInKitty = [&kitty](const QColor& color) { return readableOn(kitty.background, color, kitty.minimumContrast); };
  result.codeBackground = kitty.background;
  result.codeText = asInKitty(kitty.foreground);
  std::ranges::transform(kitty.colors, result.code.begin(), asInKitty);
  result.error = scheme ? scheme->negative : result.code[1];
  result.warning = scheme ? scheme->neutral : result.code[3];
  result.success = scheme ? scheme->positive : result.code[2];
  return result;
}

Palette Palette::mix(const Palette& from, const Palette& to, double progress) {
  Palette result;
  for (const auto member : {&Palette::background, &Palette::surface, &Palette::text, &Palette::textDim, &Palette::accent, &Palette::link, &Palette::onAccent, &Palette::line, &Palette::error, &Palette::warning, &Palette::success,
                            &Palette::codeBackground, &Palette::codeText}) {
    result.*member = mixColors(from.*member, to.*member, progress);
  }
  std::ranges::transform(from.code, to.code, result.code.begin(), [progress](const QColor& a, const QColor& b) { return mixColors(a, b, progress); });
  return result;
}

QColor readableOn(const QColor& background, const QColor& text, double minimumContrast) {
  // kitty leaves text in the color of its background alone, because that is hidden on purpose.
  if (text == background) return text;
  const double target = contrast(Qt::black, background) > contrast(Qt::white, background) ? 0 : 1;
  constexpr int kSteps = 50;
  const auto start = static_cast<double>(text.lightnessF());
  QColor result = text;
  for (int step = 1; step <= kSteps && contrast(result, background) < minimumContrast; ++step) {
    const double lightness = std::lerp(start, target, static_cast<double>(step) / kSteps);
    result = QColor::fromHslF(std::max(0.0F, text.hslHueF()), text.hslSaturationF(), static_cast<float>(lightness)).toRgb();
  }
  return result;
}

QColor mixColors(const QColor& from, const QColor& to, double amount) {
  const auto channel = [amount](int a, int b) { return static_cast<int>(std::lround(a + (b - a) * amount)); };
  return {channel(from.red(), to.red()), channel(from.green(), to.green()), channel(from.blue(), to.blue())};
}

}  // namespace peek
