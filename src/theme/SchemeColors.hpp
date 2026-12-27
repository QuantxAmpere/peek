#pragma once

#include <QByteArray>
#include <QColor>
#include <optional>

namespace peek {

// The colors that a Qt palette has no place for, from a KDE color scheme. themez writes one for every theme.
struct SchemeColors {
  QColor background;
  QColor inactive;
  QColor negative;
  QColor neutral;
  QColor positive;

  // Nothing if a color is missing.
  static std::optional<SchemeColors> parse(const QByteArray& scheme);
};

}  // namespace peek
