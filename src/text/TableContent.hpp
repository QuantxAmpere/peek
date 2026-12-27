#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QFont>
#include <vector>

#include "blocks/RowProvider.hpp"
#include "text/TableHeader.hpp"

namespace peek {

// A cell as it is shown.
struct TableCell {
  QString text;
  bool isRight = false;
  bool isBold = false;
};

// The rows of a table for a TableView. Knows where the columns are; what is in them comes from the
// subclasses.
class TableContent : public RowProvider {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")
  Q_PROPERTY(peek::RowProvider* header READ header CONSTANT)
  Q_PROPERTY(double tableWidth READ tableWidth NOTIFY columnsChanged)  // at the normal size of the font

 public:
  static constexpr double kGap = 24;       // between two columns
  static constexpr double kFontSize = 13;  // for which the widths are

  explicit TableContent(QObject* parent = nullptr);

  virtual RowProvider* header() { return &header_; }

  double tableWidth() const { return edges_.empty() ? 0 : edges_.back(); }

  int columnCount() const { return static_cast<int>(edges_.size()); }

  // The columns that a range goes through, in pixels at some size of the font.
  std::pair<int, int> columnsIn(const RowMetrics& metrics) const;
  // The place for the text in a column.
  std::pair<double, double> columnAt(int column, double fontSize) const;

  virtual QString title(int column) const = 0;
  virtual bool isRight(int column) const = 0;

  void pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) override;

  bool isWide() const override { return true; }

  // The column whose right edge can be dragged at this place, or -1.
  Q_INVOKABLE int edgeAt(double x, double fontSize) const;
  Q_INVOKABLE void resizeColumn(int column, double x, double fontSize);
  // What is in the cell there, if it does not fit.
  Q_INVOKABLE QString longTextAt(double row, double x, double fontSize);

  // Widths of columns that fit to these cells. For jobs.
  static std::vector<double> measure(const std::vector<std::vector<QString>>& rows, const QFont& font);

 Q_SIGNALS:
  void columnsChanged();

 protected:
  // A row's cells from one column up to another; those that are missing are empty.
  virtual void cells(qint64 row, int from, int to, std::vector<TableCell>& into) = 0;

  void setWidths(const std::vector<double>& widths);

 private:
  TableHeader header_;
  std::vector<double> edges_;  // right edges, gaps included
  std::vector<TableCell> cells_;
};

}  // namespace peek
