#include "blocks/FlowLayout.hpp"

#include <algorithm>
#include <limits>

namespace peek {

void FlowLayout::finish() {
  bottoms_.resize(fragments.size());
  tops_.resize(fragments.size());
  double bottom = std::numeric_limits<double>::lowest();
  for (std::size_t i = 0; i < fragments.size(); ++i)
    bottoms_[i] = bottom = std::max(bottom, fragments[i].area.bottom());
  double top = std::numeric_limits<double>::max();
  for (std::size_t i = fragments.size(); i-- > 0;)
    tops_[i] = top = std::min(top, fragments[i].area.top());
}

std::pair<std::size_t, std::size_t> FlowLayout::between(double top, double bottom) const {
  const auto first = std::ranges::upper_bound(bottoms_, top) - bottoms_.begin();
  const auto last = std::ranges::lower_bound(tops_, bottom) - tops_.begin();
  return {static_cast<std::size_t>(first), static_cast<std::size_t>(std::max(first, last))};
}

double FlowLayout::placeOf(double y, const FlowLayout& other) const {
  const auto next = std::ranges::upper_bound(other.landmarks, y);
  if (next == other.landmarks.begin()) return y;
  const auto index = static_cast<std::size_t>(next - other.landmarks.begin()) - 1;
  if (index >= landmarks.size()) return y;
  const auto lengthIn = [index](const FlowLayout& layout) {
    const double end = index + 1 < layout.landmarks.size() ? layout.landmarks[index + 1] : layout.height;
    return std::max(1.0, end - layout.landmarks[index]);
  };
  return landmarks[index] + ((y - other.landmarks[index]) / lengthIn(other) * lengthIn(*this));
}

}  // namespace peek
