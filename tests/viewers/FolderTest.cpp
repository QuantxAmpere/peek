#include <sys/stat.h>
#include <unistd.h>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>

#include "viewers/folder/FolderCounter.hpp"
#include "viewers/folder/FolderEntries.hpp"

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

void write(const QString& path, qsizetype size) {
  QFile file(path);
  REQUIRE(file.open(QIODevice::WriteOnly));
  file.write(QByteArray(size, 'x'));
}

FolderCount countAll(const QString& path, const std::vector<QByteArray>& asked = {}) {
  FolderCount last;
  FolderCounter(QFile::encodeName(path), asked).run(std::stop_token(), [&](FolderCount count) {
    last = std::move(count);
  });
  return last;
}

qint64 bytesOf(const FolderCount& count, FileKind kind) {
  return count.kinds.at(static_cast<std::size_t>(kind));
}

}  // namespace

TEST_CASE("The kind of a file by its name") {
  CHECK(kindOf("photo.JPG") == FileKind::kImage);
  CHECK(kindOf("a.tar.gz") == FileKind::kArchive);
  CHECK(kindOf("main.cpp") == FileKind::kCode);
  CHECK(kindOf("README") == FileKind::kOther);
  CHECK(kindOf(".png") == FileKind::kOther);
  CHECK(kindOf("a.") == FileKind::kOther);
  CHECK(kindOf("a.averyveryverylongending") == FileKind::kOther);
}

TEST_CASE("Entries of a folder") {
  const QTemporaryDir folder;
  const QDir dir(folder.path());
  dir.mkdir(u"sub"_s);
  write(dir.filePath(u"file 10"_s), 1);
  write(dir.filePath(u"file 9"_s), 2);
  write(dir.filePath(u".hidden"_s), 3);
  QFile::link(dir.filePath(u"sub"_s), dir.filePath(u"way"_s));
  QFile::link(u"/does/not/exist"_s, dir.filePath(u"broken"_s));

  const auto entries = FolderEntries::read(QFile::encodeName(folder.path()), std::stop_token());
  REQUIRE(entries);
  CHECK(entries->count == 6);
  CHECK(entries->folders == 2);
  CHECK(entries->hidden == 1);
  std::vector<QByteArray> names;
  for (const FolderEntry& each : entries->shown)
    names.push_back(each.name);
  CHECK(names == std::vector<QByteArray>{"sub", "way", ".hidden", "broken", "file 9", "file 10"});
  CHECK(entries->shown[4].size == 2);
  CHECK(entries->shown[1].isLink);

  CHECK(FolderEntries::read("/does/not/exist", std::stop_token()).error().kind == Error::Kind::kNotFound);
}

TEST_CASE("Counting everything below a folder") {
  const QTemporaryDir folder;
  const QDir dir(folder.path());
  dir.mkpath(u"a/b/c"_s);
  dir.mkdir(u"empty"_s);
  write(dir.filePath(u"top.txt"_s), 5000);
  write(dir.filePath(u"a/one.png"_s), 100);
  write(dir.filePath(u"a/b/two.png"_s), 200);
  write(dir.filePath(u"a/b/c/three.mp4"_s), 3000);
  // A second name for the same file does not take more room.
  REQUIRE(link(qPrintable(dir.filePath(u"a/b/two.png"_s)), qPrintable(dir.filePath(u"a/again.png"_s))) == 0);
  // What a link points to is not in here, and it may point to where it is itself.
  QFile::link(folder.path(), dir.filePath(u"a/round"_s));

  const FolderCount count = countAll(folder.path(), {"a", "empty"});
  CHECK(count.isDone);
  CHECK(count.files == 6);
  CHECK(count.folders == 4);
  CHECK(bytesOf(count, FileKind::kImage) == 300);
  CHECK(bytesOf(count, FileKind::kVideo) == 3000);
  CHECK(bytesOf(count, FileKind::kDocument) == 5000);
  CHECK(count.unreadable == 0);
  const qint64 link = folder.path().size();
  CHECK(count.bytes == 8300 + link);
  CHECK(count.sizes == std::vector<qint64>{3300 + link, 0});
  REQUIRE(count.largest.size() == 3);
  CHECK(count.largest[0].name == "top.txt");
  CHECK(count.largest[1].name == "a");
  CHECK(count.largest[1].isFolder);
}

TEST_CASE("Counting a folder with many and deep folders") {
  const QTemporaryDir folder;
  const QDir dir(folder.path());
  for (int i = 0; i < 1500; ++i)
    dir.mkpath(u"%1/deep"_s.arg(i));
  dir.mkpath(u"x/"_s.repeated(1200));
  const FolderCount count = countAll(folder.path());
  CHECK(count.folders == 3000 + 1200);
  CHECK(count.unreadable == 0);
}

TEST_CASE("Folders that may not be read are counted as such") {
  if (geteuid() == 0) SKIP("root may read everything");
  const QTemporaryDir folder;
  const QString closed = QDir(folder.path()).filePath(u"closed"_s);
  QDir().mkdir(closed);
  REQUIRE(chmod(qPrintable(closed), 0) == 0);
  CHECK(countAll(folder.path()).unreadable == 1);
  chmod(qPrintable(closed), 0700);
}

TEST_CASE("Counting stops when nobody wants it any more") {
  const std::stop_source stop;
  stop.request_stop();
  int published = 0;
  FolderCounter("/", {}).run(stop.get_token(), [&](const FolderCount&) { ++published; });
  CHECK(published == 0);
}
