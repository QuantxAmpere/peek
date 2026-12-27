#include "text/TableContent.hpp"

#include <QFontMetricsF>
#include <algorithm>

namespace peek {
namespace {

constexpr double kNarrowest = 40;
constexpr double kWidest = 420;
constexpr double kGrab = 6;

}  // namespace

TableContent::TableContent(QObject* parent) : RowProvider(parent), header_(*this) {}

std::pair<int, int> TableContent::columnsIn(const RowMetrics& metrics) const {
  const double scale = metrics.fontSize / kFontSize;
  const auto from = std::ranges::upper_bound(edges_, metrics.left / scale);
  const auto to = std::ranges::lower_bound(edges_, metrics.right / scale);
  return {static_cast<int>(from - edges_.begin()),
          std::min(columnCount(), static_cast<int>(to - edges_.begin()) + 1)};
}

std::pair<double, double> TableContent::columnAt(int column, double fontSize) const {
  const double scale = fontSize / kFontSize;
  const double start = column == 0 ? 0 : edges_[static_cast<std::size_t>(column) - 1];
  return {start * scale, (edges_[static_cast<std::size_t>(column)] - start - kGap) * scale};
}

void TableContent::pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) {
  const auto [from, to] = columnsIn(metrics);
  if (from >= to) return;
  cells_.clear();
  cells(row, from, to, cells_);
  for (std::size_t i = 0; i < cells_.size(); ++i) {
    TableCell& cell = cells_[i];
    if (cell.text.isEmpty()) continue;
    const auto [x, width] = columnAt(from + static_cast<int>(i), metrics.fontSize);
    into.push_back({.x = x,
                    .width = width,
                    .text = std::move(cell.text),
                    .style = {.ink = Ink::kText, .isBold = cell.isBold},
                    .spans = {},
                    .font = RowFont::kUi,
                    .isRight = cell.isRight});
  }
}

int TableContent::edgeAt(double x, double fontSize) const {
  const double place = (x * kFontSize / fontSize) + (kGap / 2);
  const auto next = std::ranges::lower_bound(edges_, place - kGrab);
  return next != edges_.end() && *next <= place + kGrab ? static_cast<int>(next - edges_.begin()) : -1;
}

void TableContent::resizeColumn(int column, double x, double fontSize) {
  if (column < 0 || column >= columnCount()) return;
  const auto index = static_cast<std::size_t>(column);
  const double start = column == 0 ? 0 : edges_[index - 1];
  const double end = std::max(start + kNarrowest + kGap, (x * kFontSize / fontSize) + (kGap / 2));
  const double moved = end - edges_[index];
  for (std::size_t i = index; i < edges_.size(); ++i)
    edges_[i] += moved;
  Q_EMIT columnsChanged();
  Q_EMIT reset();
  Q_EMIT header_.reset();
}

QString TableContent::longTextAt(double row, double x, double fontSize) {
  const auto [from, to] = columnsIn({.character = 0, .fontSize = fontSize, .left = x, .right = x});
  if (from >= columnCount() || from >= to) return {};
  std::vector<TableCell> cell;
  cells(static_cast<qint64>(row), from, from + 1, cell);
  if (cell.empty()) return {};
  // As wide as it would be at a guess, because the exact font is only known where it is drawn.
  const double width = columnAt(from, fontSize).second;
  const bool isLong = static_cast<double>(cell.front().text.size()) * fontSize * 0.5 > width;
  return isLong ? cell.front().text : QString();
}

std::vector<double> TableContent::measure(const std::vector<std::vector<QString>>& rows, const QFont& font) {
  QFont sized = font;
  sized.setPixelSize(static_cast<int>(kFontSize));
  const QFontMetricsF metrics(sized);
  std::vector<double> widths;
  for (const auto& row : rows) {
    if (widths.size() < row.size()) widths.resize(row.size(), kNarrowest);
    for (std::size_t i = 0; i < row.size(); ++i) {
      if (widths[i] < kWidest && !row[i].isEmpty())
        widths[i] = std::max(
            widths[i], metrics.horizontalAdvance(row[i].first(std::min<qsizetype>(row[i].size(), 100))) + 2);
    }
  }
  for (double& width : widths)
    width = std::min(width, kWidest);
  return widths;
}

void TableContent::setWidths(const std::vector<double>& widths) {
  edges_.clear();
  double edge = 0;
  for (const double width : widths)
    edges_.push_back(edge += width + kGap);
  Q_EMIT columnsChanged();
  Q_EMIT reset();
  Q_EMIT header_.reset();
}

}  // namespace peek
