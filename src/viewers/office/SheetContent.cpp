#include "viewers/office/SheetContent.hpp"

#include <QFontMetricsF>
#include <algorithm>
#include <utility>

namespace peek {
namespace {

constexpr qint64 kRowsToMeasure = 200;
constexpr int kFewestColumns = 1;
constexpr double kNarrowest = 8;
constexpr double kEndless = 1e5;

QString inOneLine(QString text) {
  return std::move(text).replace(u'\n', u' ');
}

QColor inkOn(const QColor& fill) {
  return qGray(fill.rgb()) > 140 ? Qt::black : Qt::white;
}

Qt::Alignment alignmentOf(const SheetCell& cell, const SheetStyle& style) {
  if (style.alignment != Qt::Alignment()) return style.alignment;
  if (cell.kind == SheetCell::Kind::kNumber) return Qt::AlignRight;
  const bool isWord = cell.kind == SheetCell::Kind::kBoolean || cell.kind == SheetCell::Kind::kError;
  return isWord ? Qt::AlignHCenter : Qt::AlignLeft;
}

}  // namespace

void SheetContent::setSheet(std::shared_ptr<const Sheet> sheet, const std::vector<double>& widths) {
  sheet_ = std::move(sheet);
  setWidths(widths);
  Q_EMIT countChanged();
  Q_EMIT header_.countChanged();
  Q_EMIT header_.reset();
}

void SheetContent::setLonger(std::shared_ptr<const Sheet> sheet) {
  sheet_ = std::move(sheet);
  Q_EMIT countChanged();
}

QString SheetContent::title(int column) const {
  QString name;
  for (int left = column + 1; left > 0; left = (left - 1) / 26)
    name.prepend(QChar(u'A' + ((left - 1) % 26)));
  return name;
}

void SheetContent::pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) {
  piecesOf(row + frozen(), metrics, into);
}

void SheetContent::piecesOf(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) const {
  if (!sheet_) return;
  const auto [from, to] = columnsIn(metrics);
  const std::span<const SheetCell> cells = sheet_->row(row);
  const double gap = kGap * metrics.fontSize / kFontSize;
  const auto endOf = [&](int column) {
    const auto [x, width] = columnAt(std::min(column, columnCount() - 1), metrics.fontSize);
    return x + width;
  };
  std::vector<RowPiece> texts;  // on top of all colors
  for (std::size_t i = 0; i < cells.size(); ++i) {
    const SheetCell& cell = cells[i];
    if (std::cmp_greater_equal(cell.column, std::min(to, columnCount()))) break;
    const SheetStyle& style = sheet_->book->style(cell.style);
    const double x = columnAt(cell.column, metrics.fontSize).first;
    const int covered = sheet_->merged.value(Sheet::key(sheet_->numberOf(row), cell.column), 1);
    const Qt::Alignment alignment = alignmentOf(cell, style);
    double end = endOf(cell.column + covered - 1);
    if (style.fill.isValid() && end > x && cell.column + covered > from)
      into.push_back({.x = x - (gap / 2),
                      .width = end - x + gap,
                      .text = {},
                      .style = {},
                      .spans = {},
                      .fill = style.fill});
    if (cell.kind == SheetCell::Kind::kEmpty) continue;
    // A long text goes on over the empty cells next to it.
    const bool isText = cell.kind == SheetCell::Kind::kText || cell.kind == SheetCell::Kind::kOwnText;
    if (isText && covered == 1 && alignment == Qt::AlignLeft) {
      std::size_t next = i + 1;
      while (next < cells.size() && cells[next].kind == SheetCell::Kind::kEmpty)
        ++next;
      end = next < cells.size() ? endOf(cells[next].column - 1) : x + kEndless;
    }
    if (end <= x || end < metrics.left) continue;
    texts.push_back({.x = x,
                     .width = end - x,
                     .text = inOneLine(sheet_->text(cell)),
                     .style = {.ink = cell.kind == SheetCell::Kind::kError ? Ink::kError : Ink::kText,
                               .isBold = style.isBold},
                     .spans = {},
                     .font = RowFont::kUi,
                     .isRight = alignment == Qt::AlignRight,
                     .isCentered = alignment == Qt::AlignHCenter,
                     // The colors of texts are made for white paper, or for the color behind them.
                     .color = !style.fill.isValid() ? QColor()
                              : style.ink.isValid() ? style.ink
                                                    : inkOn(style.fill)});
  }
  std::ranges::move(texts, std::back_inserter(into));
}

void SheetContent::cells(qint64 row, int from, int to, std::vector<TableCell>& into) {
  if (!sheet_) return;
  into.resize(static_cast<std::size_t>(std::max(0, to - from)));
  for (const SheetCell& cell : sheet_->row(row + frozen())) {
    if (std::cmp_greater_equal(cell.column, from) && std::cmp_less(cell.column, to))
      into[static_cast<std::size_t>(cell.column - from)].text = sheet_->text(cell);
  }
}

std::vector<double> SheetContent::widthsOf(const Sheet& sheet, const QFont& font) {
  QFont sized = font;
  sized.setPixelSize(static_cast<int>(kFontSize));
  const double digit = QFontMetricsF(sized).horizontalAdvance(u'0');
  const auto count = static_cast<std::size_t>(std::max(sheet.columns, kFewestColumns));
  // Those that nobody has given a width get as much as they need.
  std::vector<std::vector<QString>> rows;
  for (qint64 row = 0; row < std::min(kRowsToMeasure, sheet.rowCount()); ++row) {
    std::vector<QString>& texts = rows.emplace_back(count);
    for (const SheetCell& cell : sheet.row(row)) {
      const bool isMerged = sheet.merged.contains(Sheet::key(sheet.numberOf(row), cell.column));
      // It goes on over the columns next to it, if there are any.
      const bool isTitle = sheet.row(row).size() == 1 && cell.kind != SheetCell::Kind::kNumber &&
                           cell.column + 1 < sheet.columns;
      if (!isMerged && !isTitle) texts[cell.column] = sheet.text(cell);
    }
  }
  std::vector<double> widths = measure(rows, sized);
  widths.resize(count, digit * 8);
  for (std::size_t i = 0; i < std::min(count, sheet.widths.size()); ++i) {
    if (sheet.widths[i] == 0) widths[i] = -kGap;
    // What a file says includes the space around the text.
    if (sheet.widths[i] > 0) widths[i] = std::max(kNarrowest, (sheet.widths[i] * digit * 1.12) - kGap + 10);
  }
  return widths;
}

}  // namespace peek
