#include "viewers/office/SheetHeader.hpp"

#include "viewers/office/SheetContent.hpp"

namespace peek {

qint64 SheetHeader::count() const {
  return 1 + content_.frozen();
}

qint64 SheetHeader::numberOf(qint64 row) const {
  return row == 0 || !content_.sheet() ? 0 : content_.sheet()->numberOf(row - 1);
}

void SheetHeader::pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) {
  if (row > 0) {
    content_.piecesOf(row - 1, metrics, into);
    return;
  }
  const auto [from, to] = content_.columnsIn(metrics);
  for (int column = from; column < to; ++column) {
    const auto [x, width] = content_.columnAt(column, metrics.fontSize);
    if (width <= 0) continue;
    into.push_back({.x = x,
                    .width = width,
                    .text = content_.title(column),
                    .style = {.ink = Ink::kTextDim},
                    .spans = {},
                    .font = RowFont::kUi,
                    .isCentered = true});
  }
}

}  // namespace peek
