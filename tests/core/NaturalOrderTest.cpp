#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

#include "core/NaturalOrder.hpp"

using peek::comesBefore;

TEST_CASE("Names in the order that people expect") {
  CHECK(comesBefore("file 9", "file 10"));
  CHECK_FALSE(comesBefore("file 10", "file 9"));
  CHECK(comesBefore("a", "B"));
  CHECK(comesBefore("B", "c"));
  CHECK(comesBefore("a", "a1"));
  CHECK(comesBefore("a", "aa"));
  CHECK_FALSE(comesBefore("a", "a"));
  CHECK(comesBefore("2 b", "10 a"));
}

TEST_CASE("The order of names that only differ a little is always the same") {
  // Exactly one of the two, or sorting would go wrong.
  CHECK(comesBefore("A", "a") != comesBefore("a", "A"));
  CHECK(comesBefore("01", "1") != comesBefore("1", "01"));
  CHECK(comesBefore("1", "1a"));
  CHECK(comesBefore("01", "1a"));
  std::vector<std::string> names = {"b", "10", "01", "1", "a", "A", "a10", "a9", "a09", ""};
  std::ranges::sort(names, [](const auto& one, const auto& other) { return comesBefore(one, other); });
  CHECK(names.front().empty());
  CHECK(std::ranges::is_sorted(names,
                               [](const auto& one, const auto& other) { return comesBefore(one, other); }));
  CHECK(names.back() == "b");
}
