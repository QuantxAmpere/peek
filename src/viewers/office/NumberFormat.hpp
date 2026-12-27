#pragma once

#include <QString>
#include <QStringView>
#include <vector>

#include "viewers/office/FormatCode.hpp"

namespace peek {

// How a spreadsheet writes a number: "#,##0.00", "dd.mm.yyyy", "0%". The code is parsed once in the
// constructor; number() and text() only walk the parts, because they run for every visible cell while the
// sheet scrolls.
class NumberFormat {
 public:
  // The code as in the file, for example `#,##0.00;[Red]-#,##0.00;"-"`. An empty one is "General".
  explicit NumberFormat(QStringView code = u"General");
  // One of the formats that files only name by a number (numFmtId 0 to 49). "General" for those that are
  // unknown.
  static NumberFormat builtIn(int id);

  bool isDate() const;  // has a date or a time in the section for positive numbers
  // `is1904`: whether days are counted from 1904 instead of 1900.
  QString number(double value, bool is1904 = false) const;
  // What the fourth section makes of a text; the text itself without one.
  QString text(const QString& value) const;

 private:
  std::vector<FormatSection> sections_;
};

}  // namespace peek
