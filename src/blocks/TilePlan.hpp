#pragma once

#include <QPointF>
#include <QRect>
#include <QRectF>
#include <QSizeF>
#include <QTransform>
#include <compare>
#include <span>
#include <vector>

namespace peek {

inline constexpr int kTileSize = 512;

struct TileKey {
  int generation = 0;  // counts the sources
  int part = 0;
  double scale = 1;
  int x = 0;
  int y = 0;

  auto operator<=>(const TileKey&) const = default;
};

// What of the content is seen, and how.
struct TileView {
  QSizeF size;        // in pixels of the screen
  QPointF center;     // the place of the content in the middle of the view
  double zoom = 1;    // pixels of the screen per unit of the content
  double angle = 0;   // clockwise, in degrees
  QPointF direction;  // where the view moves to over the content; zero if it stands still

  // From the content to the pixels of the view.
  QTransform transform() const;
  // The part of the content that the view shows, or a little more if it is turned.
  QRectF area() const;
};

struct TilePart {
  QPointF position;
  QSizeF size;
};

// The pixels that a tile covers in its enlarged part. Tiles at the end are smaller.
QRect tilePixels(QSizeF partSize, const TileKey& key);

// The same in units of the content.
QRectF tileArea(const TilePart& part, const TileKey& key);

struct TilePlan {
  std::vector<TileKey> tiles;  // the most urgent first
  std::size_t visible = 0;     // that many of them, from the start, are visible
};

// The tiles for a view: visible ones from the middle outward, then those in the direction of the movement,
// then those behind.
TilePlan planTiles(std::span<const TilePart> parts, const TileView& view, double scale, int generation);

struct PartPlan {
  std::vector<int> parts;   // the most urgent first
  std::size_t visible = 0;  // that many of them, from the start, are visible
};

// The parts that are visible, and those up to `screens` screens away: first ahead, then behind.
PartPlan planParts(std::span<const TilePart> parts, const TileView& view, double screens);

}  // namespace peek
