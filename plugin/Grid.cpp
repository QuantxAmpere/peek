#include "Grid.hpp"

namespace peek_thunar {

std::optional<int> neighbor(const Grid& grid, int current, int dx, int dy, bool wrap) {
  if (wrap && grid.count > 1) {
    if (current == grid.count - 1 && dx + dy > 0) return 0;
    if (current == 0 && dx + dy < 0) return grid.count - 1;
  }
  const auto exists = [&grid](int index) { return index >= 0 && index < grid.count; };
  // Items follow each other along a line: a row in the icon view, a column in the compact view.
  const int along = grid.fillsRows ? dx : dy;
  const int across = grid.fillsRows ? dy : dx;
  if (along != 0) return exists(current + along) ? std::optional(current + along) : std::nullopt;
  if (across == 0) return std::nullopt;

  const auto lineOf = [&grid](Cell cell) { return grid.fillsRows ? cell.row : cell.column; };
  const auto placeOf = [&grid](Cell cell) { return grid.fillsRows ? cell.column : cell.row; };
  const Cell start = grid.cellAt(current);
  const int wantedLine = lineOf(start) + across;
  std::optional<int> best;
  for (int index = current + across; exists(index); index += across) {
    const Cell cell = grid.cellAt(index);
    const int line = lineOf(cell);
    if (line == lineOf(start)) continue;
    if (line != wantedLine) break;
    // A shorter line ends before the place; its last item is the closest one.
    if (placeOf(cell) <= placeOf(start) || !best) best = index;
    if (across > 0 ? placeOf(cell) >= placeOf(start) : placeOf(cell) <= placeOf(start)) break;
  }
  return best;
}

}  // namespace peek_thunar
