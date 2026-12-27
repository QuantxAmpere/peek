#pragma once

#include <QStringView>
#include <cstdint>
#include <stop_token>
#include <vector>

#include "text/TextFile.hpp"

namespace peek {

// A line that is too long for the window, in parts below each other.
struct WrappedLine {
  std::vector<int> starts;  // of the parts, in characters; the first one is 0
  int indent = 0;           // columns before all parts but the first, so that they stay below their beginning
};

// Breaks between words if it can.
WrappedLine wrapLine(QStringView line, int columns);

// The lines of a file as rows of a window.
class LineRows {
 public:
  LineRows() = default;
  LineRows(const TextFile& file, int columns, const std::stop_token& stop);

  bool isEmpty() const { return before_.empty(); }

  int columns() const { return columns_; }

  qint64 count() const { return before_.empty() ? 0 : before_.back(); }

  qint64 lineOf(qint64 row) const;

  qint64 rowOf(qint64 line) const;  // the first one

 private:
  std::vector<std::uint32_t> before_;  // rows before each line, and at the end all of them
  int columns_ = 0;
};

}  // namespace peek
