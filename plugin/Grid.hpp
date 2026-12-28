#pragma once

#include <functional>
#include <optional>

namespace peek_thunar {

struct Cell {
  int row = 0;
  int column = 0;
};

struct Grid {
  int count = 0;
  bool fillsRows = true;            // the icon view does, the compact view fills columns
  std::function<Cell(int)> cellAt;  // may be slow, so it is only asked for items near the current one
};

// The item next to `current` in the direction, one of dx and dy being -1 or 1. Nothing at the first and last
// item, or with `wrap` the one at the other end.
std::optional<int> neighbor(const Grid& grid, int current, int dx, int dy, bool wrap = false);

}  // namespace peek_thunar
