#include "viewers/csv/CsvContent.hpp"

#include <algorithm>

namespace peek {
namespace {

constexpr qint64 kRowsToMeasure = 200;
constexpr double kMostlyNumbers = 0.9;

// A, B, … Z, AA, AB, …
QString letters(int column) {
  QString name;
  for (int left = column + 1; left > 0; left = (left - 1) / 26)
    name.prepend(QChar(u'A' + ((left - 1) % 26)));
  return name;
}

QString inOneLine(QString text) {
  return std::move(text).replace(u'\n', u'\u21b5');
}

}  // namespace

CsvColumns CsvColumns::find(const CsvFile& file, const QFont& font) {
  CsvColumns columns;
  std::vector<CsvFile::Row> rows;
  for (qint64 i = 0; i < std::min(kRowsToMeasure, file.rowCount()); ++i)
    rows.push_back(file.row(i));
  std::vector<int> filled;
  std::vector<int> numbers;
  for (const CsvFile::Row& row : rows) {
    filled.resize(std::max(filled.size(), row.size()));
    numbers.resize(filled.size());
    for (std::size_t i = 0; i < row.size(); ++i) {
      filled[i] += row[i].isEmpty() ? 0 : 1;
      numbers[i] += CsvFile::isNumber(row[i]) ? 1 : 0;
    }
  }
  for (std::size_t i = 0; i < filled.size(); ++i)
    columns.areNumbers.push_back(filled[i] > 0 && numbers[i] >= kMostlyNumbers * filled[i]);
  columns.titles = file.header();
  if (columns.titles.empty()) {
    for (std::size_t i = 0; i < filled.size(); ++i)
      columns.titles.push_back(letters(static_cast<int>(i)));
  }
  rows.push_back(columns.titles);
  columns.areNumbers.resize(std::max(columns.areNumbers.size(), columns.titles.size()));
  for (CsvFile::Row& row : rows) {
    for (QString& cell : row)
      cell = inOneLine(std::move(cell));
  }
  QFont bold = font;
  bold.setBold(true);
  columns.widths = TableContent::measure(rows, bold);
  return columns;
}

void CsvContent::setFile(std::shared_ptr<const CsvFile> file, const CsvColumns& columns) {
  file_ = std::move(file);
  columns_ = columns;
  setWidths(columns_.widths);
  Q_EMIT countChanged();
}

void CsvContent::setLonger(std::shared_ptr<const CsvFile> file) {
  file_ = std::move(file);
  Q_EMIT countChanged();
}

QString CsvContent::title(int column) const {
  const auto index = static_cast<std::size_t>(column);
  return index < columns_.titles.size() ? columns_.titles[index] : letters(column);
}

bool CsvContent::isRight(int column) const {
  const auto index = static_cast<std::size_t>(column);
  return index < columns_.areNumbers.size() && columns_.areNumbers[index];
}

void CsvContent::cells(qint64 row, int from, int to, std::vector<TableCell>& into) {
  if (!file_) return;
  CsvFile::Row all = file_->row(row);
  for (int i = from; i < std::min(to, static_cast<int>(all.size())); ++i) {
    QString& text = all[static_cast<std::size_t>(i)];
    into.push_back({.text = inOneLine(std::move(text)), .isRight = isRight(i)});
  }
}

}  // namespace peek
