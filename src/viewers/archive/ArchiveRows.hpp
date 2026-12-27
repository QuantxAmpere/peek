#pragma once

#include <memory>
#include <unordered_set>

#include "core/JobPool.hpp"
#include "ui/EntryRows.hpp"
#include "viewers/archive/ArchiveTree.hpp"

namespace peek {

// The files of an archive as a tree whose folders can be opened.
class ArchiveRows : public EntryRows {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")

 public:
  explicit ArchiveRows(JobPool& jobs, QObject* parent = nullptr) : EntryRows(parent), jobs_(jobs) {}

  const std::shared_ptr<const ArchiveTree>& tree() const { return tree_; }

  // What was opened stays open: the new tree is the same one with more in it.
  void setTree(std::shared_ptr<const ArchiveTree> tree);

  qint64 count() const override { return static_cast<qint64>(rows_.size()); }

  std::vector<Column> columns() const override;
  bool toggle(double at, bool all) override;

 protected:
  Entry entry(qint64 row) const override;

 private:
  using Id = ArchiveTree::Id;

  struct Row {
    Id id = 0;
    int depth = 0;
  };

  struct Laid {
    std::shared_ptr<const ArchiveTree> tree;
    std::unordered_set<Id> open;
    std::vector<Row> rows;
  };

  static Laid lay(std::shared_ptr<const ArchiveTree> tree, std::unordered_set<Id> open);
  void take(Laid laid);

  JobPool& jobs_;
  std::shared_ptr<const ArchiveTree> tree_;
  std::unordered_set<Id> open_;
  std::vector<Row> rows_;
  bool isTouched_ = false;  // somebody has opened or closed something
  Job laying_;
};

}  // namespace peek
