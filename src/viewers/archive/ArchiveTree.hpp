#pragma once

#include <QByteArray>
#include <QHash>
#include <cstdint>
#include <span>
#include <vector>

namespace peek {

// What an archive says about one file in it. -1 stands for unknown.
struct ArchiveEntry {
  qint64 size = -1;
  qint64 packed = -1;
  qint64 modified = -1;  // seconds since 1970
  bool isFolder = false;
  bool isLink = false;
  bool isEncrypted = false;
};

// The files and folders of an archive. Made for millions of them, so there is one block for all names. An
// entry keeps its number for good, and folders come before what is in them.
class ArchiveTree {
 public:
  using Id = std::uint32_t;

  static constexpr Id kRoot = 0;

  struct Node {
    ArchiveEntry entry;
    std::uint64_t name = 0;  // where it begins
    std::uint32_t length = 0;
    Id parent = kRoot;
  };

  ArchiveTree();

  // `path` is UTF-8. Folders that are only mentioned in paths are made up.
  void add(QByteArrayView path, const ArchiveEntry& entry);
  // Adds up the folders and puts everything in order. Has to come before children().
  void finish();

  std::size_t size() const { return nodes_.size(); }

  const Node& node(Id id) const { return nodes_[id]; }

  QByteArrayView name(Id id) const;

  // Folders first, then by name.
  std::span<const Id> children(Id id) const;

  qint64 files() const { return files_; }

  qint64 folders() const { return static_cast<qint64>(nodes_.size()) - 1 - files_; }

  // Of all files together.
  const ArchiveEntry& total() const { return nodes_.front().entry; }

  bool hasPackedSizes() const { return hasPacked_; }

  bool hasEncrypted() const { return hasEncrypted_; }

  qint64 memoryCost() const;

 private:
  Id folder(QByteArrayView path);
  Id append(Id parent, QByteArrayView name, const ArchiveEntry& entry);

  std::vector<Node> nodes_;
  QByteArray names_;
  QHash<QByteArray, Id> folders_;  // by their paths
  std::vector<Id> order_;          // the children of all folders one after the other
  std::vector<std::uint32_t> firstChild_;
  qint64 files_ = 0;
  bool hasPacked_ = false;
  bool hasEncrypted_ = false;
};

}  // namespace peek
