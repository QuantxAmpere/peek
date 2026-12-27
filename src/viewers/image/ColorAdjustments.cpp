#include "viewers/image/ColorAdjustments.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>

namespace peek {
namespace {

// How bright the three colors are for the eye.
constexpr float kRed = 0.2126F;
constexpr float kGreen = 0.7152F;
constexpr float kBlue = 0.0722F;

QMatrix4x4 scaledAround(float factor, float middle) {
  const float rest = middle * (1 - factor);
  return {factor, 0, 0, rest, 0, factor, 0, rest, 0, 0, factor, rest, 0, 0, 0, 1};
}

// 0: only the brightness is left, 1: nothing changes.
QMatrix4x4 saturated(float amount) {
  const float rest = 1 - amount;
  const float red = kRed * rest;
  const float green = kGreen * rest;
  const float blue = kBlue * rest;
  return {
      red + amount, green, blue, 0, red, green + amount, blue, 0, red, green, blue + amount, 0, 0, 0, 0, 1};
}

// Turns the colors around gray without changing how bright they are, like hue-rotate() in CSS.
QMatrix4x4 turned(float degrees) {
  const float angle = degrees * std::numbers::pi_v<float> / 180;
  const float cos = std::cos(angle);
  const float sin = std::sin(angle);
  return {kRed + (cos * (1 - kRed)) - (sin * kRed),
          kGreen - (cos * kGreen) - (sin * kGreen),
          kBlue - (cos * kBlue) + (sin * (1 - kBlue)),
          0,
          kRed - (cos * kRed) + (sin * 0.143F),
          kGreen + (cos * (1 - kGreen)) + (sin * 0.140F),
          kBlue - (cos * kBlue) - (sin * 0.283F),
          0,
          kRed - (cos * kRed) - (sin * (1 - kRed)),
          kGreen - (cos * kGreen) + (sin * kGreen),
          kBlue + (cos * (1 - kBlue)) + (sin * kBlue),
          0,
          0,
          0,
          0,
          1};
}

// `order`: where red, green and blue are in a pixel of four channels.
template <typename Channel>
void applyTo(std::span<Channel> row, const std::array<std::size_t, 3>& order, const QMatrix4x4& colors) {
  constexpr auto kLargest = static_cast<float>(std::numeric_limits<Channel>::max());
  std::array<std::array<float, 4>, 3> rows{};
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 4; ++j)
      rows[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)] = colors(i, j) * (j == 3 ? kLargest : 1);
  }
  for (std::size_t i = 0; i + 3 < row.size(); i += 4) {
    const std::array<float, 3> old = {static_cast<float>(row[i + order[0]]),
                                      static_cast<float>(row[i + order[1]]),
                                      static_cast<float>(row[i + order[2]])};
    for (std::size_t channel = 0; channel < 3; ++channel) {
      const auto& by = rows[channel];
      const float value = (by[0] * old[0]) + (by[1] * old[1]) + (by[2] * old[2]) + by[3];
      // Never negative, so this is right, and much faster than std::lround() for millions of pixels.
      // NOLINTNEXTLINE(bugprone-incorrect-roundings)
      row[i + order[channel]] = static_cast<Channel>(std::clamp(value, 0.0F, kLargest) + 0.5F);
    }
  }
}

}  // namespace

QMatrix4x4 ColorAdjustments::matrix() const {
  // The first one is on the right.
  QMatrix4x4 all;
  if (hue != 0) all *= turned(static_cast<float>(hue));
  if (isGray)
    all *= saturated(0);
  else if (saturation != 0)
    all *= saturated(1 + (static_cast<float>(saturation) / kMost));
  if (contrast != 0) {
    const float part = static_cast<float>(contrast) / kMost;
    all *= scaledAround(part < 0 ? 1 + part : 1 + (2 * part), 0.5F);
  }
  if (brightness != 0) all *= scaledAround(std::exp2(static_cast<float>(brightness) / kMost), 0);
  return all;
}

void ColorAdjustments::apply(QImage& image) const {
  if (*this == ColorAdjustments()) return;
  const bool isDeep = image.depth() == 64;
  if (isDeep)
    image.convertTo(image.hasAlphaChannel() ? QImage::Format_RGBA64 : QImage::Format_RGBX64);
  else
    image.convertTo(image.hasAlphaChannel() ? QImage::Format_ARGB32 : QImage::Format_RGB32);
  const QMatrix4x4 colors = matrix();
  const auto channels = static_cast<std::size_t>(image.width()) * 4;
  for (int y = 0; y < image.height(); ++y) {
    uchar* line = image.scanLine(y);
    if (isDeep)
      applyTo(std::span(reinterpret_cast<std::uint16_t*>(line), channels), {0, 1, 2}, colors);
    else
      applyTo(std::span(line, channels), {2, 1, 0}, colors);  // blue comes first
  }
}

}  // namespace peek
