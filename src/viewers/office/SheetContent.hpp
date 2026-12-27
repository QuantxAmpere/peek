#pragma once

#include <memory>

#include "text/TableContent.hpp"
#include "viewers/office/Sheet.hpp"
#include "viewers/office/SheetHeader.hpp"

namespace peek {

// The cells of a sheet for a TableView, below those that are frozen.
class SheetContent : public TableContent {
  Q_OBJECT

 public:
  explicit SheetContent(QObject* parent = nullptr) : TableContent(parent), header_(*this) {}

  void setSheet(std::shared_ptr<const Sheet> sheet, const std::vector<double>& widths);
  // The same one, with more rows.
  void setLonger(std::shared_ptr<const Sheet> sheet);

  const std::shared_ptr<const Sheet>& sheet() const { return sheet_; }

  RowProvider* header() override { return &header_; }

  int frozen() const { return sheet_ ? sheet_->frozen : 0; }

  qint64 count() const override { return sheet_ ? sheet_->rowCount() - sheet_->frozen : 0; }

  qint64 numberOf(qint64 row) const override {
    return sheet_ ? sheet_->numberOf(row + sheet_->frozen) : row + 1;
  }

  QString title(int column) const override;

  bool isRight(int /*column*/) const override { return false; }

  void pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) override;
  // The same for any row of the sheet.
  void piecesOf(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) const;

  // How wide the columns are. For jobs.
  static std::vector<double> widthsOf(const Sheet& sheet, const QFont& font);

 protected:
  void cells(qint64 row, int from, int to, std::vector<TableCell>& into) override;

 private:
  std::shared_ptr<const Sheet> sheet_;
  SheetHeader header_;
};

}  // namespace peek
