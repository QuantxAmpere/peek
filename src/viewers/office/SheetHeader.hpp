#pragma once

#include "blocks/RowProvider.hpp"

namespace peek {

class SheetContent;

// The letters of the columns, and below them the rows of the sheet that never move.
class SheetHeader : public RowProvider {
  Q_OBJECT

 public:
  explicit SheetHeader(const SheetContent& content) : content_(content) {}

  qint64 count() const override;
  void pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) override;

  qint64 numberOf(qint64 row) const override;

  bool isWide() const override { return true; }

 private:
  const SheetContent& content_;
};

}  // namespace peek
