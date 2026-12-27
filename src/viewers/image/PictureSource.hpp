#pragma once

#include "blocks/TileSource.hpp"

namespace peek {

// One picture that stands for something of another size: a thumbnail, the first rows of an image, a frame of
// an animation.
class PictureSource : public TileSource {
 public:
  PictureSource(QImage picture, QSizeF size, bool isUnfinished = false)
      : picture_(std::move(picture)), size_(size), isUnfinished_(isUnfinished) {}

  QSizeF partSize(int /*part*/) const override { return size_; }

  double sharpScale(double /*zoom*/) const override { return 0; }

  bool hasAlpha() const override { return picture_.hasAlphaChannel(); }

  bool isUnfinished() const override { return isUnfinished_; }

  bool isPixels() const override { return true; }

  QImage overview(int /*part*/) const override { return picture_; }

  double overviewScale(int /*part*/) const override { return picture_.width() / size_.width(); }

  QImage render(int /*part*/, double /*scale*/, QRect /*pixels*/,
                const std::stop_token& /*stop*/) const override {
    return {};
  }

 private:
  QImage picture_;
  QSizeF size_;
  bool isUnfinished_;
};

}  // namespace peek
