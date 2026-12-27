#include "blocks/TilePlan.hpp"

#include <algorithm>
#include <array>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "blocks/TileCache.hpp"

using namespace peek;
using Catch::Approx;

namespace {

constexpr std::array kLarge = {TilePart{.position = {}, .size = {10'000, 8'000}}};

TileView lookingAt(QPointF center, double zoom = 1) {
  return {.size = {1'600, 1'000}, .center = center, .zoom = zoom, .angle = 0, .direction = {}};
}

QImage tile() {
  return {kTileSize, kTileSize, QImage::Format_RGB32};
}

}  // namespace

TEST_CASE("The tiles cover everything that is visible") {
  TileView view = lookingAt({GENERATE(0.0, 4'321.5, 10'000.0), 3'000}, GENERATE(0.3, 1.0, 2.7));
  view.angle = GENERATE(0, 30, 90);
  const double scale = std::min(1.0, view.zoom);
  const TilePlan plan = planTiles(kLarge, view, scale, 1);
  const QRectF visible = view.area() & QRectF(QPointF(), kLarge[0].size);
  for (int i = 0; i <= 20; ++i) {
    for (int j = 0; j <= 20; ++j) {
      const QPointF point(visible.left() + (visible.width() * (i + 0.5) / 21),
                          visible.top() + (visible.height() * (j + 0.5) / 21));
      const auto covers = [&](const TileKey& key) { return tileArea(kLarge[0], key).contains(point); };
      const auto shown = std::span(plan.tiles).first(plan.visible);
      REQUIRE(std::ranges::count_if(shown, covers) == 1);
    }
  }
}

TEST_CASE("Tiles lie next to each other without a gap") {
  const double scale = GENERATE(1.0, 0.37, 0.05123);
  const TileKey left{.scale = scale, .x = 0, .y = 0};
  const TileKey right{.scale = scale, .x = 1, .y = 0};
  if (tilePixels(kLarge[0].size, right).isEmpty()) return;
  CHECK(tileArea(kLarge[0], left).right() == Approx(tileArea(kLarge[0], right).left()));
}

TEST_CASE("Visible tiles come first, from the middle outward, then those ahead") {
  TileView view = lookingAt({5'000, 4'000});
  view.direction = {1, 0};
  const TilePlan plan = planTiles(kLarge, view, 1, 1);
  REQUIRE(plan.visible > 1);
  REQUIRE(plan.visible < plan.tiles.size());
  CHECK(tileArea(kLarge[0], plan.tiles.front()).contains(view.center));
  const QRectF firstAhead = tileArea(kLarge[0], plan.tiles[plan.visible]);
  CHECK(firstAhead.center().x() > view.center.x());
  CHECK_FALSE(firstAhead.intersects(view.area()));
  CHECK(tileArea(kLarge[0], plan.tiles.back()).center().x() < view.center.x());
  // Three times as far ahead as behind.
  const auto farthest = std::ranges::max(plan.tiles, {}, &TileKey::x);
  CHECK(tileArea(kLarge[0], farthest).right() >= 5'000 + 800 + (1.5 * 1'600));
}

TEST_CASE("Nothing is planned outside of the parts") {
  const std::array pages = {TilePart{.position = {0, 0}, .size = {600, 800}},
                            TilePart{.position = {0, 820}, .size = {600, 800}},
                            TilePart{.position = {0, 50'000}, .size = {600, 800}}};
  const TilePlan plan = planTiles(pages, lookingAt({300, 810}), 1, 1);
  CHECK(std::ranges::any_of(plan.tiles, [](const TileKey& key) { return key.part == 0; }));
  CHECK(std::ranges::any_of(plan.tiles, [](const TileKey& key) { return key.part == 1; }));
  CHECK(std::ranges::none_of(plan.tiles, [](const TileKey& key) { return key.part == 2; }));
  CHECK(std::ranges::none_of(
      plan.tiles, [&](const TileKey& key) { return tileArea(pages[0], key).isEmpty() && key.part == 0; }));
}

TEST_CASE("Small pictures are planned for parts far away, those ahead first") {
  std::vector<TilePart> pages;
  pages.reserve(100);
  for (int i = 0; i < 100; ++i)
    pages.push_back({.position = {0, i * 1'000.0}, .size = {600, 980}});
  TileView view = lookingAt({300, 50'500});
  view.direction = {0, -1};
  const PartPlan plan = planParts(pages, view, 8);
  REQUIRE(plan.visible >= 1);
  CHECK(plan.parts.front() == 50);
  CHECK(plan.parts[plan.visible] == 49);
  CHECK(std::ranges::min(plan.parts) == 42);
  CHECK(std::ranges::max(plan.parts) == 58);
}

TEST_CASE("The cache forgets what nobody has looked at, and nothing that is seen now") {
  const qint64 size = tile().sizeInBytes();
  TileCache cache(2 * size);
  const TileKey a{.x = 0};
  const TileKey b{.x = 1};
  const TileKey c{.x = 2};
  for (const TileKey& key : {a, b, c})
    cache.insert(key, tile(), {});
  cache.startFrame();
  cache.see(a);
  cache.startFrame();
  cache.see(c);
  cache.trim();
  CHECK(cache.contains(a));
  CHECK_FALSE(cache.contains(b));
  CHECK(cache.contains(c));
  CHECK(cache.bytes() == 2 * size);

  for (const TileKey& key : {a, b, c}) {
    cache.insert(key, tile(), {});
    cache.see(key);
  }
  cache.trim();
  CHECK(cache.bytes() == 3 * size);

  cache.dropOtherGenerations(7);
  CHECK(cache.bytes() == 0);
}
