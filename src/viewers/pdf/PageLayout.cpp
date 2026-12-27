#include "viewers/pdf/PageLayout.hpp"

#include <algorithm>

namespace peek {

PageLayout::PageLayout(std::vector<QSizeF> sizes) : sizes_(std::move(sizes)) {
  tops_.reserve(sizes_.size());
  double y = kGap;
  for (const QSizeF& size : sizes_) {
    tops_.push_back(y);
    y += size.height() + kGap;
    width_ = std::max(width_, size.width());
  }
  height_ = y;
}

int PageLayout::pageAt(double y) const {
  const auto after = std::ranges::upper_bound(tops_, y);
  return std::max(0, static_cast<int>(after - tops_.begin()) - 1);
}

}  // namespace peek
