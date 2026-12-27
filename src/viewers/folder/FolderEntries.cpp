#include "viewers/folder/FolderEntries.hpp"

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <memory>

#include "core/NaturalOrder.hpp"

namespace peek {
namespace {

struct CloseFolder {
  void operator()(DIR* folder) const { closedir(folder); }
};

bool isDots(const char* name) {
  return std::strcmp(name, ".") == 0 || std::strcmp(name, "..") == 0;
}

}  // namespace

Result<FolderEntries> FolderEntries::read(const QByteArray& path, const std::stop_token& stop) {
  const std::unique_ptr<DIR, CloseFolder> folder(opendir(path.constData()));
  if (!folder) return std::unexpected(Error::fromErrno(errno));
  const int descriptor = dirfd(folder.get());

  FolderEntries result;
  constexpr int kBetweenChecks = 256;
  // NOLINTNEXTLINE(concurrency-mt-unsafe): only this thread uses this folder
  while (const dirent* each = readdir(folder.get())) {
    if (isDots(each->d_name)) continue;
    if (result.count % kBetweenChecks == 0 && stop.stop_requested()) return result;
    FolderEntry entry{
        .name = each->d_name, .isFolder = each->d_type == DT_DIR, .isLink = each->d_type == DT_LNK};
    if (each->d_type == DT_LNK || each->d_type == DT_UNKNOWN) {
      struct stat target{};
      entry.isFolder =
          fstatat(descriptor, each->d_name, &target, AT_NO_AUTOMOUNT) == 0 && S_ISDIR(target.st_mode);
    }
    ++result.count;
    if (entry.isFolder) ++result.folders;
    if (entry.name.startsWith('.')) ++result.hidden;
    result.shown.push_back(std::move(entry));
  }

  const auto shown = static_cast<std::ptrdiff_t>(std::min(result.shown.size(), kMostShown));
  std::ranges::partial_sort(result.shown, result.shown.begin() + shown,
                            [](const FolderEntry& first, const FolderEntry& second) {
                              if (first.isFolder != second.isFolder) return first.isFolder;
                              return comesBefore(first.name, second.name);
                            });
  result.shown.resize(static_cast<std::size_t>(shown));
  int done = 0;
  for (FolderEntry& entry : result.shown) {
    if (++done % kBetweenChecks == 0 && stop.stop_requested()) return result;
    struct stat info{};
    if (fstatat(descriptor, entry.name.constData(), &info, AT_NO_AUTOMOUNT) != 0 &&
        fstatat(descriptor, entry.name.constData(), &info, AT_NO_AUTOMOUNT | AT_SYMLINK_NOFOLLOW) != 0)
      continue;
    entry.size = info.st_size;
    entry.modified = info.st_mtim.tv_sec;
  }
  return result;
}

}  // namespace peek
