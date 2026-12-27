#pragma once

#include <QXmlStreamReader>

#include "viewers/office/Sheet.hpp"

namespace peek {

// Takes the XML of a sheet apart.
class SheetReader {
 public:
  SheetReader(const QByteArray& data, std::shared_ptr<const Workbook> book) : xml_(data) {
    sheet_.book = std::move(book);
  }

  void read(const std::stop_token& stop, const std::function<void(std::shared_ptr<const Sheet>)>& publish);

  Sheet take() { return std::move(sheet_); }

  // The column of "AB12", counted from 0. -1 if it is none.
  static int columnOf(QStringView reference);
  static int rowOf(QStringView reference);  // 12

 private:
  void readColumn();
  void readRow();
  void readCell(int column);
  void readMerge();
  void readPane();
  void fillRowsUpTo(qint64 number);

  QXmlStreamReader xml_;
  Sheet sheet_;
  qint64 number_ = 0;  // of the last row
  double defaultWidth_ = -1;
  bool hasHidden_ = false;
};

}  // namespace peek
