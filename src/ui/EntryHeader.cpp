#include "ui/EntryHeader.hpp"

#include <ranges>

#include "ui/EntryRows.hpp"

namespace peek {

void EntryHeader::pieces(qint64 /*row*/, const RowMetrics& metrics, std::vector<RowPiece>& into) {
  const double scale = metrics.fontSize / 13;
  into.push_back(
      {.text = QStringLiteral("Name"), .style = {.ink = Ink::kTextDim}, .spans = {}, .font = RowFont::kUi});
  double x = rows_.width();
  const std::vector<EntryRows::Column> columns = rows_.columns();
  for (const EntryRows::Column& column : std::views::reverse(columns)) {
    const double width = column.width * scale;
    x -= width;
    into.push_back({.x = x,
                    .width = width,
                    .text = column.title,
                    .style = {.ink = Ink::kTextDim},
                    .spans = {},
                    .font = RowFont::kUi,
                    .isRight = true});
  }
}

}  // namespace peek
