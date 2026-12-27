#include "blocks/FlowLayout.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace peek;

namespace {

FlowLayout layoutOf(const std::vector<QRectF>& areas) {
  FlowLayout layout;
  for (const QRectF& area : areas)
    layout.fragments.push_back({.area = area, .what = FlowBox()});
  layout.finish();
  return layout;
}

}  // namespace

TEST_CASE("What can be seen between two heights") {
  // The second one is long, and lies behind the two after it.
  const FlowLayout layout =
      layoutOf({{0, 0, 10, 10}, {0, 20, 10, 100}, {0, 20, 10, 10}, {0, 60, 10, 10}, {0, 130, 10, 10}});
  using Range = std::pair<std::size_t, std::size_t>;
  CHECK(layout.between(0, 15) == Range{0, 1});
  CHECK(layout.between(80, 90) == Range{1, 4});
  CHECK(layout.between(125, 200) == Range{4, 5});
  CHECK(layout.between(200, 300) == Range{5, 5});
  CHECK(FlowLayout().between(0, 100) == Range{0, 0});
}

TEST_CASE("A place is found again after the width has changed") {
  FlowLayout wide;
  wide.landmarks = {0, 100, 200};
  wide.height = 300;
  FlowLayout narrow;
  narrow.landmarks = {0, 200, 500};
  narrow.height = 700;
  CHECK(narrow.placeOf(100, wide) == 200);
  CHECK(narrow.placeOf(150, wide) == 350);
  CHECK(narrow.placeOf(250, wide) == 600);
  CHECK(wide.placeOf(350, narrow) == 150);
}
