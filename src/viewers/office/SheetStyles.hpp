#pragma once

#include <QByteArray>
#include <QColor>
#include <QHash>
#include <array>
#include <vector>

#include "viewers/office/Workbook.hpp"

class QXmlStreamReader;

namespace peek {

// Reads the styles of an Excel file.
class SheetStyles {
 public:
  static void read(const QByteArray& styles, const QByteArray& theme, Workbook& into);

  // Lighter for a positive `tint` up to 1, darker for a negative one down to -1.
  static QColor tinted(const QColor& color, double tint);

 private:
  struct Font {
    bool isBold = false;
    QColor color;
  };

  void readTheme(const QByteArray& data);
  void readFonts(QXmlStreamReader& xml);
  void readFills(QXmlStreamReader& xml);
  void readFormats(QXmlStreamReader& xml);
  void readCells(QXmlStreamReader& xml, Workbook& into);
  std::size_t formatOf(int id, Workbook& into);
  // The current element has the color in its attributes, in one of four ways.
  QColor color(const QXmlStreamReader& xml) const;

  std::vector<QColor> theme_;
  std::vector<Font> fonts_;
  std::vector<QColor> fills_;
  QHash<int, QString> codes_;            // of the file's own number formats
  QHash<int, std::size_t> formatsById_;  // that are in the workbook already
};

}  // namespace peek
