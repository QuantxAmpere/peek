#include "viewers/image/PixelPyramid.hpp"

#include <algorithm>
#include <cstdint>
#include <span>

namespace peek {
namespace {

constexpr int kSmallest = 256;

std::uint32_t average(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
  constexpr std::uint32_t kEven = 0x00ff00ff;
  constexpr std::uint32_t kHalf = 0x00020002;
  const std::uint32_t even = (a & kEven) + (b & kEven) + (c & kEven) + (d & kEven) + kHalf;
  const std::uint32_t odd =
      ((a >> 8) & kEven) + ((b >> 8) & kEven) + ((c >> 8) & kEven) + ((d >> 8) & kEven) + kHalf;
  return ((even >> 2) & kEven) | (((odd >> 2) & kEven) << 8);
}

void halve(std::span<const std::uint32_t> upper, std::span<const std::uint32_t> lower,
           std::span<std::uint32_t> to) {
  const std::size_t pairs = upper.size() / 2;
  for (std::size_t x = 0; x < pairs; ++x)
    to[x] = average(upper[2 * x], upper[(2 * x) + 1], lower[2 * x], lower[(2 * x) + 1]);
  if (to.size() > pairs) to[pairs] = average(upper.back(), upper.back(), lower.back(), lower.back());
}

}  // namespace

PixelPyramid::PixelPyramid(QSize size, bool hasAlpha) {
  if (add(QImage(size, hasAlpha ? QImage::Format_ARGB32_Premultiplied : QImage::Format_RGB32)))
    addSmallerLevels();
}

PixelPyramid::PixelPyramid(QImage image) {
  if (!add(std::move(image))) return;
  addSmallerLevels();
  if (!isNull()) setFinishedRows(size().height());
}

bool PixelPyramid::add(QImage image) {
  if (image.isNull()) {
    levels_.clear();
    return false;
  }
  uchar* bits = image.bits();
  const qsizetype stride = image.bytesPerLine();
  levels_.push_back({.image = std::move(image), .bits = bits, .stride = stride});
  return true;
}

void PixelPyramid::addSmallerLevels() {
  for (;;) {
    const QImage& last = levels_.back().image;
    const QSize size = last.size();
    const int longest = std::max(size.width(), size.height());
    if (longest > kOverviewSize) overview_ = levelCount();
    if (longest <= kSmallest) return;
    if (!add(QImage((size.width() + 1) / 2, (size.height() + 1) / 2, last.format()))) return;
  }
}

void PixelPyramid::setFinishedRows(int count) {
  levels_.front().finished = count;
  for (std::size_t i = 1; i < levels_.size(); ++i) {
    const Level& from = levels_[i - 1];
    Level& to = levels_[i];
    const int fromHeight = from.image.height();
    const int ready = from.finished == fromHeight ? to.image.height() : from.finished / 2;
    const auto row = [](const Level& level, int y) {
      auto* pixels = reinterpret_cast<std::uint32_t*>(level.bits + (y * level.stride));
      return std::span(pixels, static_cast<std::size_t>(level.image.width()));
    };
    for (int y = to.finished; y < ready; ++y)
      halve(row(from, 2 * y), row(from, std::min((2 * y) + 1, fromHeight - 1)), row(to, y));
    to.finished = ready;
  }
}

qint64 PixelPyramid::bytes() const {
  qint64 bytes = 0;
  for (const Level& level : levels_)
    bytes += level.image.sizeInBytes();
  return bytes;
}

}  // namespace peek
