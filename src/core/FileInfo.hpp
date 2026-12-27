#pragma once

#include <sys/stat.h>
#include <QByteArray>
#include <QMimeType>
#include <QString>
#include <cstdint>
#include <optional>

#include "core/Error.hpp"

namespace peek {

// Identifies one state of one file. A file that was written to since has another key.
struct FileKey {
  QByteArray uri;
  std::uint64_t size = 0;
  std::int64_t modifiedNs = 0;

  bool operator==(const FileKey&) const = default;
};

// What is known about a file without understanding its content.
struct FileInfo {
  QByteArray uri;
  QByteArray path;               // empty if the file is not local
  struct statx stat{};           // of the target, if it is a symlink
  std::optional<Error> problem;  // why there is no `stat` or no `head`
  bool exists = false;
  bool isSymlink = false;
  QByteArray linkTarget;
  QMimeType mime;
  QByteArray head;      // the first 4 KB of a regular file
  bool isText = false;  // whether the head is nothing but text, whatever the name says

  QString name() const;
  FileKey key() const;

  bool isLocal() const { return !path.isEmpty(); }

  bool isBrokenLink() const { return isSymlink && !exists; }

  bool isFolder() const { return exists && S_ISDIR(stat.stx_mode); }

  bool isRegular() const { return exists && S_ISREG(stat.stx_mode); }
};

// Whether these are the first bytes of a text: valid UTF-8 or marked as UTF-16, without control characters
// that no text has.
bool looksLikeText(QByteArrayView head);

// Reads the information. Touches the disk, so only call it in a job.
FileInfo probeFile(const QByteArray& uri);

}  // namespace peek
