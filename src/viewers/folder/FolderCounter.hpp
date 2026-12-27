#pragma once

#include <QByteArray>
#include <QHash>
#include <array>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <stop_token>
#include <string_view>
#include <vector>

#include "viewers/folder/FileKinds.hpp"

namespace peek {

// A direct entry of the folder with everything in it.
struct FolderShare {
  QByteArray name;
  qint64 bytes = 0;
  bool isFolder = false;
};

// Everything below a folder, as far as it has been counted.
struct FolderCount {
  qint64 files = 0;
  qint64 folders = 0;
  qint64 bytes = 0;
  qint64 onDisk = 0;
  qint64 unreadable = 0;                   // folders
  qint64 otherSystems = 0;                 // file systems that are mounted in it and were left out
  std::array<qint64, kFileKinds> kinds{};  // bytes
  std::vector<FolderShare> largest;        // of the direct entries, at most ten
  std::vector<qint64> sizes;               // of the folders that were asked for
  bool isDone = false;
};

// Counts with several threads. Opens every folder relative to the one that it is in, so that no path is ever
// put together or looked up again.
class FolderCounter {
 public:
  // `asked` are the names of the direct folders whose sizes are wanted.
  FolderCounter(QByteArray path, const std::vector<QByteArray>& asked);

  // Returns when all is counted or it was stopped. Publishes about ten times a second, the last one is the
  // result.
  void run(const std::stop_token& stop, const std::function<void(FolderCount)>& publish);

 private:
  static constexpr std::size_t kMostLargest = 10;

  struct Folder;

  struct Task {
    std::shared_ptr<const Folder> parent;
    QByteArray name;
    int top = -1;  // in tops_: the direct entry that it belongs to; -1 is the folder itself
  };

  // What one thread has found since it told the others.
  struct Found {
    FolderCount count;
    std::vector<Task> tasks;
    std::vector<FolderShare> files;  // directly in the folder
  };

  void work(const std::stop_token& stop);
  void readFolder(const Task& task, const std::stop_token& stop);
  void readEntry(const std::shared_ptr<const Folder>& folder, const char* name, int top, Found& found);
  void hand(Found& found, int top);
  bool isFirstLink(unsigned major, unsigned minor, std::uint64_t inode);
  FolderCount snapshot();

  QByteArray path_;
  QHash<QByteArray, int> asked_;

  std::mutex mutex_;  // for all below
  std::condition_variable_any changed_;
  std::vector<Task> tasks_;  // the last one goes first, so that few folders are open at a time
  int busy_ = 0;
  FolderCount count_;
  std::vector<FolderShare> tops_;   // the direct folders
  std::vector<FolderShare> files_;  // the largest direct files

  std::mutex linksMutex_;
  std::set<std::pair<std::uint64_t, std::uint64_t>> links_;  // files with several names, by device and inode
};

}  // namespace peek
