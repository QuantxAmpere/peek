#include "Grid.hpp"

#include <catch2/catch_test_macros.hpp>
#include <cstdlib>

using namespace peek_thunar;

namespace {

// 0 1 2
// 3 4 5
// 6 7
Grid rows(int count = 8) {
  return {.count = count, .fillsRows = true, .cellAt = [](int i) { return Cell{.row = i / 3, .column = i % 3}; }};
}

// 0 3 6
// 1 4 7
// 2 5
Grid columns() {
  return {.count = 8, .fillsRows = false, .cellAt = [](int i) { return Cell{.row = i % 3, .column = i / 3}; }};
}

}  // namespace

TEST_CASE("The icon view moves like the arrow keys") {
  CHECK(neighbor(rows(), 4, 0, 1) == 7);
  CHECK(neighbor(rows(), 4, 0, -1) == 1);
  CHECK(neighbor(rows(), 4, 1, 0) == 5);
  CHECK(neighbor(rows(), 4, -1, 0) == 3);
}

TEST_CASE("A row goes on in the next one") {
  CHECK(neighbor(rows(), 2, 1, 0) == 3);
  CHECK(neighbor(rows(), 3, -1, 0) == 2);
}

TEST_CASE("A shorter last row ends at its last item") {
  CHECK(neighbor(rows(), 5, 0, 1) == 7);
}

TEST_CASE("Nothing happens at the ends") {
  CHECK_FALSE(neighbor(rows(), 0, -1, 0));
  CHECK_FALSE(neighbor(rows(), 1, 0, -1));
  CHECK_FALSE(neighbor(rows(), 7, 1, 0));
  CHECK_FALSE(neighbor(rows(), 6, 0, 1));
  CHECK_FALSE(neighbor(rows(1), 0, 0, 1));
}

TEST_CASE("The first item can come after the last one") {
  CHECK(neighbor(rows(), 7, 1, 0, true) == 0);
  CHECK(neighbor(rows(), 7, 1, 1, true) == 0);
  CHECK(neighbor(rows(), 0, -1, 0, true) == 7);
  CHECK(neighbor(columns(), 7, 1, 0, true) == 0);
  CHECK(neighbor(columns(), 0, 0, -1, true) == 7);
  CHECK(neighbor(rows(), 6, 1, 0, true) == 7);
  CHECK_FALSE(neighbor(rows(), 6, 0, 1, true));  // below is nothing, but it is not the last one
  CHECK_FALSE(neighbor(rows(1), 0, 1, 0, true));
}

TEST_CASE("The compact view fills columns") {
  CHECK(neighbor(columns(), 4, 0, 1) == 5);
  CHECK(neighbor(columns(), 2, 0, 1) == 3);
  CHECK(neighbor(columns(), 4, 1, 0) == 7);
  CHECK(neighbor(columns(), 5, 1, 0) == 7);
  CHECK(neighbor(columns(), 4, -1, 0) == 1);
}

TEST_CASE("Only items nearby are looked at") {
  int asked = 0;
  const Grid grid{.count = 100'000, .fillsRows = true, .cellAt = [&asked](int i) {
                    ++asked;
                    return Cell{.row = i / 10, .column = i % 10};
                  }};
  CHECK(neighbor(grid, 50'000, 0, 1) == 50'010);
  CHECK(asked <= 12);
}
