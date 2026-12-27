#pragma once

#include <QImage>
#include <QMatrix4x4>

namespace peek {

// What the edit panel does to the colors of an image. All of it is one matrix, which the graphics card uses
// for the preview and apply() for the file, so that both look the same.
struct ColorAdjustments {
  static constexpr int kMost = 100;     // of all but the hue, in both directions
  static constexpr int kMostHue = 180;  // degrees

  bool isGray = false;
  int brightness = 0;
  int contrast = 0;
  int saturation = 0;
  int hue = 0;

  bool operator==(const ColorAdjustments&) const = default;

  // For red, green, blue (0 to 1) and 1.
  QMatrix4x4 matrix() const;

  // Changes an image in place. Its format may become another one with as many bits, without premultiplied
  // alpha.
  void apply(QImage& image) const;
};

}  // namespace peek
