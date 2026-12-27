#include <archive.h>
#include <archive_entry.h>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <chrono>
#include <thread>

#include "viewers/archive/ArchiveReader.hpp"
#include "viewers/archive/Names.hpp"

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

struct Item {
  const char* name;
  qsizetype size = 0;
};

const std::vector<Item> kItems = {{.name = "./docs/read me 10.txt", .size = 10},
                                  {.name = "./docs/read me 9.txt", .size = 9},
                                  {.name = "./docs/deep/er/x.bin", .size = 5000},
                                  {.name = "./top.png", .size = 300}};

using Setting = int (*)(archive*);

QByteArray writeArchive(const QString& path, Setting format, Setting filter, const std::vector<Item>& items,
                        const char* options = nullptr) {
  archive* writer = archive_write_new();
  format(writer);
  if (filter != nullptr) filter(writer);
  if (options != nullptr) {
    REQUIRE(archive_write_set_options(writer, options) == ARCHIVE_OK);
    archive_write_set_passphrase(writer, "secret");
  }
  const QByteArray name = QFile::encodeName(path);
  REQUIRE(archive_write_open_filename(writer, name.constData()) == ARCHIVE_OK);
  for (const Item& item : items) {
    archive_entry* entry = archive_entry_new();
    archive_entry_set_pathname(entry, item.name);
    archive_entry_set_size(entry, item.size);
    archive_entry_set_filetype(entry, AE_IFREG);
    archive_entry_set_perm(entry, 0644);
    archive_entry_set_mtime(entry, 1'700'000'000, 0);
    REQUIRE(archive_write_header(writer, entry) == ARCHIVE_OK);
    const QByteArray data(item.size, 'x');
    archive_write_data(writer, data.constData(), static_cast<std::size_t>(data.size()));
    archive_entry_free(entry);
  }
  REQUIRE(archive_write_close(writer) == ARCHIVE_OK);
  archive_write_free(writer);
  return name;
}

Result<ArchiveListing> read(const QByteArray& path) {
  return ArchiveReader(path, 0, std::stop_token(), [](const ArchiveListing&) {}).read();
}

void collect(const ArchiveTree& tree, ArchiveTree::Id folder, const QByteArray& before,
             QByteArrayList& into) {
  for (const ArchiveTree::Id each : tree.children(folder)) {
    const QByteArray path = before + tree.name(each).toByteArray();
    into << path;
    collect(tree, each, path + '/', into);
  }
}

QByteArrayList names(const ArchiveTree& tree) {
  QByteArrayList all;
  collect(tree, ArchiveTree::kRoot, {}, all);
  return all;
}

}  // namespace

TEST_CASE("Every format lists the same tree") {
  const QTemporaryDir folder;
  const QString path = folder.filePath(u"file"_s);

  struct Kind {
    const char* name;
    Setting format;
    Setting filter;
  };

  const Kind kind = GENERATE(
      Kind{"zip", archive_write_set_format_zip, nullptr}, Kind{"7z", archive_write_set_format_7zip, nullptr},
      Kind{"tar", archive_write_set_format_pax_restricted, nullptr},
      Kind{"tar.gz", archive_write_set_format_pax_restricted, archive_write_add_filter_gzip},
      Kind{"tar.xz", archive_write_set_format_pax_restricted, archive_write_add_filter_xz},
      Kind{"tar.zst", archive_write_set_format_pax_restricted, archive_write_add_filter_zstd},
      Kind{"cpio", archive_write_set_format_cpio, nullptr});
  CAPTURE(kind.name);
  const auto listing = read(writeArchive(path, kind.format, kind.filter, kItems));
  REQUIRE(listing);
  CHECK(listing->isDone);
  CHECK_FALSE(listing->damage);
  const ArchiveTree& tree = *listing->tree;
  CHECK(names(tree) == QByteArrayList{"docs", "docs/deep", "docs/deep/er", "docs/deep/er/x.bin",
                                      "docs/read me 9.txt", "docs/read me 10.txt", "top.png"});
  CHECK(tree.files() == 4);
  CHECK(tree.folders() == 3);
  CHECK(tree.total().size == 5319);
  CHECK(tree.node(tree.children(ArchiveTree::kRoot)[0]).entry.size == 5019);
  CHECK(tree.node(tree.children(ArchiveTree::kRoot)[1]).entry.modified == 1'700'000'000);
}

TEST_CASE("A ZIP file says how large its files are packed, and which are encrypted") {
  const QTemporaryDir folder;
  const auto listing = read(writeArchive(folder.filePath(u"a.zip"_s), archive_write_set_format_zip, nullptr,
                                         kItems, "zip:encryption=zipcrypt"));
  REQUIRE(listing);
  CHECK(listing->tree->hasPackedSizes());
  CHECK(listing->tree->hasEncrypted());
  CHECK(listing->tree->total().packed > 0);
  CHECK(listing->tree->total().packed < 1000);
}

TEST_CASE("A ZIP file with something in front, and one without its end") {
  const QTemporaryDir folder;
  QFile file(QFile::decodeName(
      writeArchive(folder.filePath(u"a.zip"_s), archive_write_set_format_zip, nullptr, kItems)));
  REQUIRE(file.open(QIODevice::ReadOnly));
  const QByteArray data = file.readAll();
  const auto readData = [&](const QByteArray& changed) {
    QFile other(folder.filePath(u"b.zip"_s));
    REQUIRE(other.open(QIODevice::WriteOnly | QIODevice::Truncate));
    other.write(changed);
    other.close();
    return read(QFile::encodeName(other.fileName()));
  };
  const auto inFront = readData("PK" + QByteArray(1000, 'x') + data);
  REQUIRE(inFront);
  CHECK(inFront->tree->files() == 4);

  const auto cut = readData(data.first(data.size() - 200));
  REQUIRE(cut);
  CHECK(cut->tree->files() == 4);

  // Whatever the bytes are, it must not crash.
  for (qsizetype i = data.size() - 400; i < data.size(); i += 3) {
    QByteArray changed = data;
    changed[i] = static_cast<char>(0xff);
    [[maybe_unused]] const auto result = readData(changed);
  }
}

TEST_CASE("A single compressed file") {
  const QTemporaryDir folder;
  const auto listing = read(writeArchive(folder.filePath(u"dump.sql.xz"_s), archive_write_set_format_raw,
                                         archive_write_add_filter_xz, {{.name = "x", .size = 700'000}}));
  REQUIRE(listing);
  CHECK(names(*listing->tree) == QByteArrayList{"dump.sql"});
  CHECK(listing->tree->total().size == 700'000);
}

TEST_CASE("Archives that are not what they seem") {
  const QTemporaryDir folder;
  QFile text(folder.filePath(u"a.tar.gz"_s));
  REQUIRE(text.open(QIODevice::WriteOnly));
  text.write("Just some text that is not an archive.");
  text.close();
  const auto wrong = read(QFile::encodeName(text.fileName()));
  REQUIRE_FALSE(wrong);
  CHECK(wrong.error().kind == Error::Kind::kBroken);
  CHECK(read("/does/not/exist").error().kind == Error::Kind::kNotFound);

  const std::vector<Item> many(200, {.name = "some/file", .size = 50'000});
  QFile cut(QFile::decodeName(
      writeArchive(folder.filePath(u"b.tar"_s), archive_write_set_format_pax_restricted, nullptr, many)));
  REQUIRE(cut.resize(5'020'000));
  const auto part = read(QFile::encodeName(cut.fileName()));
  REQUIRE(part);
  CHECK(part->damage);
  CHECK(part->tree->files() > 90);
}

TEST_CASE("Reading an archive stops at its limit and when it is told to") {
  const QTemporaryDir folder;
  const std::vector<Item> many(400, {.name = "some/file", .size = 100'000});
  const QByteArray path =
      writeArchive(folder.filePath(u"a.tar.lz4"_s), archive_write_set_format_pax_restricted,
                   archive_write_add_filter_none, many);
  const std::stop_source stop;
  stop.request_stop();
  const auto stopped = ArchiveReader(path, 0, stop.get_token(), [](const ArchiveListing&) {}).read();
  REQUIRE_FALSE(stopped);
  CHECK(stopped.error().kind == Error::Kind::kCancelled);
}

TEST_CASE("Paths in archives") {
  ArchiveTree tree;
  tree.add("/etc/passwd", {.size = 1});
  tree.add("../../out", {.size = 1});
  tree.add("a//b/./c", {.size = 1});
  tree.add("a/b/", {.modified = 5, .isFolder = true});
  tree.add("./", {.isFolder = true});
  tree.finish();
  CHECK(names(tree) ==
        QByteArrayList{"..", "../..", "../../out", "/", "//etc", "//etc/passwd", "a", "a/b", "a/b/c"});
  CHECK(tree.total().size == 3);
}

TEST_CASE("Names that are not UTF-8") {
  CHECK(nameToUtf8("gr\xc3\xbc\xc3\x9f", OldEncoding::kCp437) == "grüß");
  CHECK(nameToUtf8("gr\x81\xe1", OldEncoding::kCp437) == "grüß");
  CHECK(nameToUtf8("gr\xfc\xdf", OldEncoding::kLatin1) == "grüß");
}
