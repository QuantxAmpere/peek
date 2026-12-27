#pragma once

#include <memory>
#include <vector>

#include "text/TableContent.hpp"
#include "viewers/csv/CsvFile.hpp"

namespace peek {

// How the columns of a CSV file look, judging by its first rows.
struct CsvColumns {
  std::vector<double> widths;
  std::vector<bool> areNumbers;
  CsvFile::Row titles;

  static CsvColumns find(const CsvFile& file, const QFont& font);
};

class CsvContent : public TableContent {
  Q_OBJECT

 public:
  using TableContent::TableContent;

  const std::shared_ptr<const CsvFile>& file() const { return file_; }

  void setFile(std::shared_ptr<const CsvFile> file, const CsvColumns& columns);
  // The same file, but more of it.
  void setLonger(std::shared_ptr<const CsvFile> file);

  qint64 count() const override { return file_ ? file_->rowCount() : 0; }

  QString title(int column) const override;
  bool isRight(int column) const override;

 protected:
  void cells(qint64 row, int from, int to, std::vector<TableCell>& into) override;

 private:
  std::shared_ptr<const CsvFile> file_;
  CsvColumns columns_;
};

}  // namespace peek
