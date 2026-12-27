#pragma once

#include <QHash>
#include <QString>
#include <cstdint>
#include <functional>
#include <memory>
#include <stop_token>
#include <vector>

#include "viewers/office/Workbook.hpp"

namespace peek {

struct SheetCell {
  enum class Kind : std::uint8_t { kEmpty, kNumber, kText, kOwnText, kBoolean, kError };

  double value = 0;  // for texts: which one, of the workbook or of the sheet
  std::uint16_t column = 0;
  std::uint16_t style = 0;
  Kind kind = Kind::kEmpty;
};

static_assert(sizeof(SheetCell) == 16);

// The cells of one sheet, row after row.
struct Sheet {
  static constexpr std::size_t kMostCells = 20'000'000;

  std::shared_ptr<const Workbook> book;
  std::vector<std::uint32_t> rows = {0};  // the first cell of each, and where the last one ends
  std::vector<std::uint32_t> numbers;     // of the rows, if some are hidden; else they are counted from 1
  std::vector<SheetCell> cells;
  std::vector<QString> texts;
  std::vector<double> widths;  // of the columns, in characters; 0: hidden, negative: the file does not say
  QHash<std::uint64_t, int> merged;  // how many columns the cell with this key() covers
  int columns = 0;
  int frozen = 0;  // rows that stay on top
  bool hasPictures = false;
  bool isCut = false;

  qint64 rowCount() const { return static_cast<qint64>(rows.size()) - 1; }

  std::span<const SheetCell> row(qint64 index) const;
  qint64 numberOf(qint64 row) const;
  QString text(const SheetCell& cell) const;
  void dropLastRow();

  static std::uint64_t key(qint64 number, int column) {
    return (static_cast<std::uint64_t>(number) << 16U) | static_cast<std::uint64_t>(column);
  }

  // `publish` gets the first rows of a long sheet while the others are still being read.
  static Result<std::shared_ptr<const Sheet>> read(
      const std::shared_ptr<const Workbook>& book, int index, const std::stop_token& stop,
      const std::function<void(std::shared_ptr<const Sheet>)>& publish);
};

}  // namespace peek
