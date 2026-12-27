#pragma once

#include <archive.h>
#include <archive_entry.h>
#include <QByteArray>
#include <catch2/catch_test_macros.hpp>
#include <vector>

namespace peek {

struct ZipEntry {
  const char* name;
  QByteArray content;
};

// A ZIP archive with these files.
inline void writeZip(const QByteArray& path, const std::vector<ZipEntry>& entries) {
  archive* writer = archive_write_new();
  archive_write_set_format_zip(writer);
  REQUIRE(archive_write_open_filename(writer, path.constData()) == ARCHIVE_OK);
  for (const ZipEntry& each : entries) {
    archive_entry* entry = archive_entry_new();
    archive_entry_set_pathname(entry, each.name);
    archive_entry_set_size(entry, each.content.size());
    archive_entry_set_filetype(entry, AE_IFREG);
    archive_entry_set_perm(entry, 0644);
    archive_write_header(writer, entry);
    archive_write_data(writer, each.content.constData(), static_cast<std::size_t>(each.content.size()));
    archive_entry_free(entry);
  }
  archive_write_free(writer);
}

}  // namespace peek
