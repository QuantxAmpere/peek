#pragma once

#include "blocks/TileSource.hpp"
#include "viewers/image/PixelPyramid.hpp"

namespace peek {

// A decoded image.
class ImageSource : public TileSource {
 public:
  explicit ImageSource(PixelPyramid pyramid) : pyramid_(std::move(pyramid)) {}

  QSizeF partSize(int part) const override;
  double sharpScale(double zoom) const override;

  bool hasAlpha() const override { return pyramid_.hasAlpha(); }

  bool isPixels() const override { return true; }

  QImage overview(int part) const override;
  double overviewScale(int part) const override;
  QImage render(int part, double scale, QRect pixels, const std::stop_token& stop) const override;

 private:
  PixelPyramid pyramid_;
};

}  // namespace peek
