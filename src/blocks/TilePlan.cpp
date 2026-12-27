#include "blocks/TilePlan.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace peek {
namespace {

constexpr double kScreensAhead = 1.5;
constexpr double kScreensAround = 0.5;

}  // namespace

QTransform TileView::transform() const {
  return QTransform()
      .translate(size.width() / 2, size.height() / 2)
      .rotate(angle)
      .scale(zoom, zoom)
      .translate(-center.x(), -center.y());
}

QRectF TileView::area() const {
  return transform().inverted().mapRect(QRectF(QPointF(), size));
}

QRect tilePixels(QSizeF partSize, const TileKey& key) {
  const QRect whole(0, 0, static_cast<int>(std::ceil(partSize.width() * key.scale)),
                    static_cast<int>(std::ceil(partSize.height() * key.scale)));
  return QRect(key.x * kTileSize, key.y * kTileSize, kTileSize, kTileSize) & whole;
}

QRectF tileArea(const TilePart& part, const TileKey& key) {
  const QRect pixels = tilePixels(part.size, key);
  // The last pixel may reach over the end of the part.
  const QRectF area(part.position.x() + pixels.x() / key.scale, part.position.y() + pixels.y() / key.scale,
                    pixels.width() / key.scale, pixels.height() / key.scale);
  return area & QRectF(part.position, part.size);
}

TilePlan planTiles(std::span<const TilePart> parts, const TileView& view, double scale, int generation) {
  TilePlan plan;
  if (scale <= 0 || view.size.isEmpty() || view.zoom <= 0) return plan;
  const QRectF visible = view.area();
  const double aroundX = visible.width() * kScreensAround;
  const double aroundY = visible.height() * kScreensAround;
  QRectF wanted = visible.adjusted(-aroundX, -aroundY, aroundX, aroundY);
  const double aheadX = visible.width() * kScreensAhead;
  const double aheadY = visible.height() * kScreensAhead;
  if (view.direction.x() > 0) wanted.setRight(visible.right() + aheadX);
  if (view.direction.x() < 0) wanted.setLeft(visible.left() - aheadX);
  if (view.direction.y() > 0) wanted.setBottom(visible.bottom() + aheadY);
  if (view.direction.y() < 0) wanted.setTop(visible.top() - aheadY);

  struct Candidate {
    int turn;  // 0 visible, 1 ahead, 2 behind
    double distance;
    TileKey key;
  };

  std::vector<Candidate> candidates;
  for (std::size_t i = 0; i < parts.size(); ++i) {
    const TilePart& part = parts[i];
    const QRectF overlap = wanted & QRectF(part.position, part.size);
    if (overlap.isEmpty()) continue;
    const double tile = kTileSize / scale;  // in units
    const auto index = [tile](double from, double to) {
      return static_cast<int>(std::floor((to - from) / tile));
    };
    const int lastX = index(0, std::nextafter(overlap.right() - part.position.x(), 0));
    const int lastY = index(0, std::nextafter(overlap.bottom() - part.position.y(), 0));
    for (int y = index(part.position.y(), overlap.top()); y <= lastY; ++y) {
      for (int x = index(part.position.x(), overlap.left()); x <= lastX; ++x) {
        const TileKey key{
            .generation = generation, .part = static_cast<int>(i), .scale = scale, .x = x, .y = y};
        const QRectF area = tileArea(part, key);
        if (area.isEmpty()) continue;
        const QPointF away = area.center() - view.center;
        const bool isAhead = QPointF::dotProduct(away, view.direction) > 0;
        int turn = isAhead ? 1 : 2;
        if (area.intersects(visible)) turn = 0;
        candidates.push_back({.turn = turn, .distance = std::hypot(away.x(), away.y()), .key = key});
      }
    }
  }
  std::ranges::sort(candidates, {},
                    [](const Candidate& each) { return std::tuple(each.turn, each.distance, each.key); });
  plan.tiles.reserve(candidates.size());
  for (const Candidate& each : candidates) {
    plan.tiles.push_back(each.key);
    if (each.turn == 0) ++plan.visible;
  }
  return plan;
}

PartPlan planParts(std::span<const TilePart> parts, const TileView& view, double screens) {
  PartPlan plan;
  if (view.size.isEmpty() || view.zoom <= 0) return plan;
  const QRectF visible = view.area();
  const double aroundX = visible.width() * screens;
  const double aroundY = visible.height() * screens;
  const QRectF wanted = visible.adjusted(-aroundX, -aroundY, aroundX, aroundY);
  std::vector<std::tuple<int, double, int>> candidates;  // turn, distance, part
  for (std::size_t i = 0; i < parts.size(); ++i) {
    const QRectF area(parts[i].position, parts[i].size);
    if (!area.intersects(wanted)) continue;
    const QPointF away = area.center() - view.center;
    const bool isAhead = QPointF::dotProduct(away, view.direction) > 0;
    int turn = isAhead ? 1 : 2;
    if (area.intersects(visible)) turn = 0;
    candidates.emplace_back(turn, std::hypot(away.x(), away.y()), static_cast<int>(i));
  }
  std::ranges::sort(candidates);
  plan.parts.reserve(candidates.size());
  for (const auto& [turn, distance, part] : candidates) {
    plan.parts.push_back(part);
    if (turn == 0) ++plan.visible;
  }
  return plan;
}

}  // namespace peek
