#pragma once

#include <QByteArray>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <stop_token>

#include "core/Error.hpp"
#include "viewers/archive/ArchiveTree.hpp"

struct archive;
struct archive_entry;

namespace peek {

// What is known about an archive so far.
struct ArchiveListing {
  std::shared_ptr<const ArchiveTree> tree;
  double progress = 0;  // how much of the file has been read, 0 to 1
  bool isDone = false;
  bool isAtLimit = false;       // it was not allowed to read more
  bool isCut = false;           // has more files than are shown
  std::optional<Error> damage;  // it could not be read to its end
};

// Lists what is in an archive, without unpacking more than it has to. Only a compressed tar has to be
// unpacked as a whole, which can take minutes: then the files found so far are published meanwhile.
class ArchiveReader {
 public:
  static constexpr std::size_t kMostEntries = 2'000'000;

  using Publish = std::function<void(ArchiveListing)>;

  // Reads at most `mostRead` bytes of the file, if it is not 0; then the listing is not done.
  ArchiveReader(QByteArray path, qint64 mostRead, std::stop_token stop, Publish publish);

  Result<ArchiveListing> read();

 private:
  struct Source;
  struct Inside;

  Result<ArchiveListing> readZip(int file);
  Result<ArchiveListing> readOther(Source& source);
  // An archive in an archive, as in the packages of Debian. Its files are put into `folder`.
  void readInside(archive* outer, const QByteArray& folder);
  // False when there is nothing more to read.
  bool readNext(archive* from, const QByteArray& folder);
  void readSingle(archive* from, archive_entry* entry);
  void publishSometimes();
  ArchiveListing listing(bool isDone);

  QByteArray path_;
  qint64 mostRead_;
  std::stop_token stop_;
  Publish publish_;
  Source* source_ = nullptr;
  ArchiveTree tree_;
  bool isCut_ = false;
  std::optional<Error> damage_;
  std::chrono::steady_clock::time_point nextNews_;
};

}  // namespace peek
