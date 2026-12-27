#pragma once

#include <QByteArray>
#include <QColor>
#include <QString>
#include <Qt>
#include <memory>
#include <stop_token>
#include <vector>

#include "core/Error.hpp"
#include "viewers/office/NumberFormat.hpp"

namespace peek {

// How a cell looks.
struct SheetStyle {
  std::size_t format = 0;   // in Workbook::formats
  Qt::Alignment alignment;  // none: numbers to the right, text to the left
  bool isBold = false;
  QColor fill;  // none: that of the window
  QColor ink;   // none: black or white
};

// What all sheets of an Excel file (xlsx) share.
struct Workbook {
  struct Entry {
    QString name;
    QByteArray part;
  };

  QByteArray path;
  std::vector<Entry> sheets;
  int active = 0;  // the sheet that was seen last
  std::vector<QString> strings;
  std::vector<NumberFormat> formats;
  std::vector<SheetStyle> styles;
  bool is1904 = false;  // the year from which days are counted

  static Result<std::shared_ptr<const Workbook>> read(const QByteArray& path, const std::stop_token& stop);

  // One that is not there looks like nothing special.
  const SheetStyle& style(std::size_t index) const;
};

}  // namespace peek
