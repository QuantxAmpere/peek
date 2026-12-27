#pragma once

#include <QColor>
#include <QString>
#include <array>
#include <optional>

#include "theme/SchemeColors.hpp"

namespace peek {

// The colors of kitty, which themez writes for every theme.
struct KittyColors {
  QColor foreground;
  QColor background;
  std::array<QColor, 16> colors;
  QString fontFamily;  // empty if not set
  QString fontStyle;

  // Nothing if a color is missing.
  static std::optional<KittyColors> parse(const QByteArray& configuration);
  static KittyColors gruvbox(bool dark);
};

// Every color of the interface; see "Theme" in docs/spec/look.md.
struct Palette {
  QColor background;
  QColor surface;
  QColor text;
  QColor textDim;
  QColor accent;
  QColor onAccent;
  QColor line;
  QColor error;
  QColor warning;
  QColor success;
  // Code is shown like in the terminal, on the terminal's background: that is what these colors were chosen
  // for.
  QColor codeBackground;
  QColor codeText;
  std::array<QColor, 16> code;

  struct Desktop {
    QColor window;
    QColor windowText;
    QColor highlight;
    QColor highlightedText;
  };

  // Takes the colors as they are. If something is hard to read, the theme has to change, not peek.
  static Palette make(const Desktop& desktop, const KittyColors& kitty,
                      const std::optional<SchemeColors>& scheme);
  // On the way from one palette to another, for the fade between themes.
  static Palette mix(const Palette& from, const Palette& to, double progress);

  bool operator==(const Palette&) const = default;
};

QColor mixColors(const QColor& from, const QColor& to, double amount);

}  // namespace peek
