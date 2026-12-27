#include "blocks/RowNumbers.hpp"

namespace peek {

void RowNumbers::setOf(RowProvider* of) {
  if (of_ == of) return;
  if (of_) disconnect(of_, nullptr, this, nullptr);
  of_ = of;
  if (of_) connect(of_, &RowProvider::countChanged, this, &RowProvider::countChanged);
  Q_EMIT ofChanged();
  Q_EMIT countChanged();
}

void RowNumbers::setWidth(double width) {
  if (width_ == width) return;
  width_ = width;
  Q_EMIT widthChanged();
  Q_EMIT reset();
}

void RowNumbers::setCode(bool isCode) {
  isCode_ = isCode;
  Q_EMIT widthChanged();
  Q_EMIT reset();
}

void RowNumbers::pieces(qint64 row, const RowMetrics& /*metrics*/, std::vector<RowPiece>& into) {
  into.push_back({.x = 0,
                  .width = width_,
                  .text = QString::number(row + 1),
                  .style = {.ink = isCode_ ? codeInk(8) : Ink::kTextDim},
                  .spans = {},
                  .font = RowFont::kMono,
                  .isRight = true});
}

}  // namespace peek
