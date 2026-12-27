#include "text/TableHeader.hpp"

#include "text/TableContent.hpp"

namespace peek {

void TableHeader::pieces(qint64 /*row*/, const RowMetrics& metrics, std::vector<RowPiece>& into) {
  const auto [from, to] = table_.columnsIn(metrics);
  for (int column = from; column < to; ++column) {
    const auto [x, width] = table_.columnAt(column, metrics.fontSize);
    into.push_back({.x = x,
                    .width = width,
                    .text = table_.title(column),
                    .style = {.ink = Ink::kText},
                    .spans = {},
                    .font = RowFont::kUi,
                    .isRight = table_.isRight(column)});
  }
}

}  // namespace peek
