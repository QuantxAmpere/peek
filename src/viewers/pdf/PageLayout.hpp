#pragma once

#include <QPointF>
#include <QSizeF>
#include <vector>

namespace peek {

// Pages below each other with gaps between them, in points. The middle of all of them is at x = 0.
class PageLayout {
 public:
  static constexpr double kGap = 8;

  PageLayout() = default;
  explicit PageLayout(std::vector<QSizeF> sizes);

  int count() const { return static_cast<int>(sizes_.size()); }

  bool isEmpty() const { return sizes_.empty(); }

  QSizeF size(int page) const { return sizes_[static_cast<std::size_t>(page)]; }

  double top(int page) const { return tops_[static_cast<std::size_t>(page)]; }

  QPointF position(int page) const { return {-size(page).width() / 2, top(page)}; }

  double width() const { return width_; }  // of the widest page

  double height() const { return height_; }  // of everything, with a gap at both ends

  // The page at a height, or the last one above it.
  int pageAt(double y) const;

  const std::vector<QSizeF>& sizes() const { return sizes_; }

 private:
  std::vector<QSizeF> sizes_;
  std::vector<double> tops_;
  double width_ = 0;
  double height_ = 0;
};

}  // namespace peek
