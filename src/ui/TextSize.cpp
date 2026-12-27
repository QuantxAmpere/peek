#include "ui/TextSize.hpp"

#include <algorithm>
#include <cmath>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;

constexpr double kStep = 1.1;

// In the memory.
QLatin1StringView keyOf(TextSize::Kind kind) {
  return kind == TextSize::Kind::kText ? "zoomedTextSize"_L1 : "zoomedBinaryTextSize"_L1;
}

double possible(double pixels) {
  return std::clamp<double>(pixels, Settings::kSmallestText, Settings::kLargestText);
}

}  // namespace

TextSize::TextSize(Kind kind, Settings& settings, JsonFile& memory)
    : kind_(kind), settings_(settings), memory_(memory), usual_(usual()) {
  const double remembered = memory_.value(keyOf(kind_)).toDouble();
  if (settings_.rememberZoom() && remembered > 0) zoomed_ = possible(remembered);
  connect(&settings_, &Settings::changed, this, &TextSize::settingsChanged);
}

void TextSize::zoomBy(double steps) {
  setZoomed(possible(pixels() * std::pow(kStep, steps)));
}

void TextSize::reset() {
  setZoomed(0);
}

void TextSize::nextFile() {
  if (!settings_.rememberZoom()) setZoomed(0);
}

int TextSize::usual() const {
  return kind_ == Kind::kText ? settings_.textSize() : settings_.binaryTextSize();
}

void TextSize::settingsChanged() {
  if (usual_ != usual()) {
    // Whoever picks a size wants to see that one.
    usual_ = usual();
    zoomed_ = 0;
    Q_EMIT changed();
  }
  setZoomed(zoomed_);
}

void TextSize::setZoomed(double pixels) {
  if (pixels > 0 && settings_.rememberZoom())
    memory_.setValue(keyOf(kind_), pixels);
  else
    memory_.remove(keyOf(kind_));
  if (zoomed_ == pixels) return;
  zoomed_ = pixels;
  Q_EMIT changed();
}

}  // namespace peek
