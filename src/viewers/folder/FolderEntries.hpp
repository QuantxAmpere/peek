#pragma once

#include <QByteArray>
#include <stop_token>
#include <vector>

#include "core/Error.hpp"

namespace peek {

// One thing in a folder.
struct FolderEntry {
  QByteArray name;
  qint64 size = 0;
  qint64 modified = 0;  // seconds since 1970
  bool isFolder = false;
  bool isLink = false;
};

// What is directly in a folder.
struct FolderEntries {
  static constexpr std::size_t kMostShown = 5000;

  std::vector<FolderEntry> shown;  // folders first, then by name; only the first ones of a very large folder
  qint64 count = 0;
  qint64 folders = 0;
  qint64 hidden = 0;

  static Result<FolderEntries> read(const QByteArray& path, const std::stop_token& stop);
};

}  // namespace peek
