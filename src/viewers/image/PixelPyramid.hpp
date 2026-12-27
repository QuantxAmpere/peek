#pragma once

#include <QImage>
#include <vector>

namespace peek {

// An image and its halves, quarters and so on. They grow row by row together with the image, while it is
// being decoded.
class PixelPyramid {
 public:
  // The largest size of the level that a view starts with.
  static constexpr int kOverviewSize = 2048;

  PixelPyramid() = default;
  // Allocates all levels; isNull() if there is not enough memory. With alpha, the pixels are premultiplied.
  PixelPyramid(QSize size, bool hasAlpha);
  // Takes a finished image in one of the two formats.
  explicit PixelPyramid(QImage image);

  bool isNull() const { return levels_.empty(); }

  QSize size() const { return isNull() ? QSize() : levels_.front().image.size(); }

  // Where to write the image. Tell with setFinishedRows() how far it is.
  uchar* row(int y) { return levels_.front().bits + (y * levels_.front().stride); }

  void setFinishedRows(int count);

  int levelCount() const { return static_cast<int>(levels_.size()); }

  const QImage& level(int index) const { return levels_[static_cast<std::size_t>(index)].image; }

  // The scale of a level is 1 / 2^index.
  int overviewLevel() const { return overview_; }

  int finishedRows(int level) const { return levels_[static_cast<std::size_t>(level)].finished; }

  bool hasAlpha() const { return !isNull() && levels_.front().image.hasAlphaChannel(); }

  qint64 bytes() const;

 private:
  struct Level {
    QImage image;
    uchar* bits;  // asked for once, because asking copies the image if anyone else has it
    qsizetype stride;
    int finished = 0;
  };

  bool add(QImage image);
  void addSmallerLevels();

  std::vector<Level> levels_;
  int overview_ = 0;
};

}  // namespace peek
