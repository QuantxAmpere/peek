#pragma once

#include "ui/EntryRows.hpp"
#include "viewers/folder/FolderEntries.hpp"

namespace peek {

// What is directly in a folder, as a list. Its folders get their sizes while they are being counted.
class FolderRows : public EntryRows {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")

 public:
  using EntryRows::EntryRows;

  const FolderEntries& entries() const { return entries_; }

  void setEntries(FolderEntries entries);
  void setSizes(std::vector<qint64> sizes);  // of the folders, which come first

  // With one more row if there are more than are shown.
  qint64 count() const override;

  std::vector<Column> columns() const override;

 protected:
  Entry entry(qint64 row) const override;

 private:
  FolderEntries entries_;
  std::vector<qint64> sizes_;
};

}  // namespace peek
