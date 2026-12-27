#include "viewers/folder/FolderCounter.hpp"

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <thread>

namespace peek {
namespace {

using std::chrono_literals::operator""ms;

constexpr int kThreads = 4;
constexpr auto kBetweenNews = 100ms;
constexpr std::size_t kBuffer = 65'536;
constexpr int kBlock = 512;

bool isLarger(const FolderShare& first, const FolderShare& second) {
  return first.bytes > second.bytes;
}

void keepLargest(std::vector<FolderShare>& shares, std::size_t most) {
  const auto kept = static_cast<std::ptrdiff_t>(std::min(shares.size(), most));
  std::ranges::partial_sort(shares, shares.begin() + kept, isLarger);
  shares.resize(static_cast<std::size_t>(kept));
}

}  // namespace

struct FolderCounter::Folder {
  explicit Folder(int file) : descriptor(file) {}

  ~Folder() { close(descriptor); }

  Q_DISABLE_COPY_MOVE(Folder)

  int descriptor;
};

FolderCounter::FolderCounter(QByteArray path, const std::vector<QByteArray>& asked) : path_(std::move(path)) {
  for (const QByteArray& name : asked)
    asked_.insert(name, static_cast<int>(asked_.size()));
  count_.sizes.resize(asked.size());
}

void FolderCounter::run(const std::stop_token& stop, const std::function<void(FolderCount)>& publish) {
  tasks_.push_back({.parent = nullptr, .name = path_});
  std::vector<std::jthread> threads;
  threads.reserve(kThreads);
  for (int i = 0; i < kThreads; ++i)
    threads.emplace_back([this, stop] { work(stop); });
  const auto isDone = [this] { return tasks_.empty() && busy_ == 0; };
  while (!stop.stop_requested()) {
    std::unique_lock lock(mutex_);
    const bool done = changed_.wait_for(lock, stop, kBetweenNews, isDone);
    lock.unlock();
    if (stop.stop_requested()) return;
    FolderCount count = snapshot();
    count.isDone = done;
    publish(std::move(count));
    if (done) return;
  }
}

void FolderCounter::work(const std::stop_token& stop) {
  while (!stop.stop_requested()) {
    std::unique_lock lock(mutex_);
    changed_.wait(lock, stop, [this] { return !tasks_.empty() || busy_ == 0; });
    if (stop.stop_requested() || tasks_.empty()) return;
    const Task task = std::move(tasks_.back());
    tasks_.pop_back();
    ++busy_;
    lock.unlock();
    readFolder(task, stop);
    lock.lock();
    --busy_;
    if (busy_ == 0 && tasks_.empty()) changed_.notify_all();
  }
}

void FolderCounter::readFolder(const Task& task, const std::stop_token& stop) {
  const int parent = task.parent ? task.parent->descriptor : AT_FDCWD;
  // The folder itself may be a link, what is in it is not followed.
  const int flags = O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NONBLOCK | (task.parent ? O_NOFOLLOW : 0);
  const int descriptor = openat(parent, task.name.constData(), flags);
  Found found;
  if (descriptor < 0) {
    found.count.unreadable = 1;
    hand(found, task.top);
    return;
  }
  const auto folder = std::make_shared<const Folder>(descriptor);
  alignas(dirent64) std::array<char, kBuffer> buffer{};
  while (!stop.stop_requested()) {
    const ssize_t size = getdents64(descriptor, buffer.data(), buffer.size());
    if (size < 0) found.count.unreadable = 1;
    if (size <= 0) break;
    for (ssize_t at = 0; at < size;) {
      // This is how the kernel hands them over.
      const auto* entry = reinterpret_cast<const dirent64*>(buffer.data() + at);
      at += entry->d_reclen;
      const char* name = entry->d_name;
      if (std::strcmp(name, ".") != 0 && std::strcmp(name, "..") != 0)
        readEntry(folder, name, task.top, found);
    }
    hand(found, task.top);
  }
  hand(found, task.top);
}

void FolderCounter::readEntry(const std::shared_ptr<const Folder>& folder, const char* name, int top,
                              Found& found) {
  constexpr unsigned kWanted = STATX_TYPE | STATX_SIZE | STATX_BLOCKS | STATX_NLINK | STATX_INO;
  struct statx info{};
  if (statx(folder->descriptor, name, AT_SYMLINK_NOFOLLOW | AT_NO_AUTOMOUNT | AT_STATX_DONT_SYNC, kWanted,
            &info) != 0)
    return;
  if (S_ISDIR(info.stx_mode)) {
    if ((info.stx_attributes & STATX_ATTR_MOUNT_ROOT) != 0) {
      ++found.count.otherSystems;
      return;
    }
    ++found.count.folders;
    found.count.onDisk += static_cast<qint64>(info.stx_blocks) * kBlock;
    found.tasks.push_back({.parent = folder, .name = name, .top = top});
    return;
  }
  ++found.count.files;
  if (info.stx_nlink > 1 && !isFirstLink(info.stx_dev_major, info.stx_dev_minor, info.stx_ino)) return;
  const auto bytes = static_cast<qint64>(info.stx_size);
  found.count.bytes += bytes;
  found.count.onDisk += static_cast<qint64>(info.stx_blocks) * kBlock;
  found.count.kinds.at(static_cast<std::size_t>(kindOf(name))) += bytes;
  if (top < 0) found.files.push_back({.name = name, .bytes = bytes});
}

// Tells the others what was found, and gives them the folders to read.
void FolderCounter::hand(Found& found, int top) {
  keepLargest(found.files, kMostLargest);
  const std::scoped_lock lock(mutex_);
  const FolderCount& more = found.count;
  count_.files += more.files;
  count_.folders += more.folders;
  count_.bytes += more.bytes;
  count_.onDisk += more.onDisk;
  count_.unreadable += more.unreadable;
  count_.otherSystems += more.otherSystems;
  for (std::size_t i = 0; i < kFileKinds; ++i)
    count_.kinds.at(i) += more.kinds.at(i);
  if (top >= 0) {
    FolderShare& share = tops_[static_cast<std::size_t>(top)];
    share.bytes += more.bytes;
    if (const auto asked = asked_.constFind(share.name); asked != asked_.cend())
      count_.sizes[static_cast<std::size_t>(*asked)] = share.bytes;
  }
  if (!found.files.empty()) {
    files_.insert(files_.end(), found.files.begin(), found.files.end());
    keepLargest(files_, kMostLargest);
  }
  for (Task& task : found.tasks) {
    if (top < 0) {
      task.top = static_cast<int>(tops_.size());
      tops_.push_back({.name = task.name, .isFolder = true});
    }
    tasks_.push_back(std::move(task));
  }
  if (!found.tasks.empty()) changed_.notify_all();
  found = {};
}

bool FolderCounter::isFirstLink(unsigned major, unsigned minor, std::uint64_t inode) {
  const std::scoped_lock lock(linksMutex_);
  return links_.emplace((std::uint64_t{major} << 32U) | minor, inode).second;
}

FolderCount FolderCounter::snapshot() {
  const std::scoped_lock lock(mutex_);
  FolderCount count = count_;
  std::vector<FolderShare> all(kMostLargest);
  const auto end = std::ranges::partial_sort_copy(tops_, all, isLarger).out;
  all.erase(end, all.end());
  all.insert(all.end(), files_.begin(), files_.end());
  keepLargest(all, kMostLargest);
  count.largest = std::move(all);
  return count;
}

}  // namespace peek
