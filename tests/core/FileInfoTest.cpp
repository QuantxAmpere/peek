#include "core/FileInfo.hpp"

#include <sys/stat.h>
#include <unistd.h>
#include <QFile>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>
#include <fstream>

#include "core/FileUri.hpp"

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

class Folder {
 public:
  QByteArray path(const QByteArray& name) const { return QFile::encodeName(dir_.path()) + '/' + name; }

  FileInfo write(const QByteArray& name, const QByteArray& content) const {
    std::ofstream file(path(name).toStdString(), std::ios::binary);  // QFile only knows names that are text
    file.write(content.constData(), content.size());
    file.close();
    REQUIRE(file);
    return probe(name);
  }

  FileInfo probe(const QByteArray& name) const { return probeFile(uriFromPath(path(name))); }

 private:
  QTemporaryDir dir_;
};

}  // namespace

TEST_CASE("A regular file has its first bytes, its size and its type") {
  const Folder folder;
  const FileInfo info = folder.write("a.txt", QByteArray(5000, 'x'));
  CHECK(info.isRegular());
  CHECK(info.head.size() == 4096);
  CHECK(info.stat.stx_size == 5000);
  CHECK(info.mime.name() == u"text/plain"_s);
  CHECK_FALSE(info.problem);
  CHECK(info.key() == folder.probe("a.txt").key());
}

TEST_CASE("The key changes with the content") {
  const Folder folder;
  const FileKey before = folder.write("a.txt", "one").key();
  CHECK_FALSE(folder.write("a.txt", "three").key() == before);
}

TEST_CASE("Names that are not UTF-8 work") {
  const Folder folder;
  CHECK(folder.write("\xff\xfe.txt", "text").isRegular());
}

TEST_CASE("The content decides between TypeScript and video") {
  const Folder folder;
  CHECK(folder.write("a.ts", "export const a: number = 1;\n").mime.inherits(u"text/plain"_s));
  QByteArray stream(4096, '\xff');
  for (qsizetype i = 0; i < stream.size(); i += 188)
    stream[i] = 'G';
  CHECK(folder.write("b.ts", stream).mime.name() == u"video/mp2t"_s);
}

TEST_CASE("Everything that is not a file is told apart") {
  const Folder folder;
  REQUIRE(symlink("nowhere", folder.path("broken").constData()) == 0);
  REQUIRE(mkfifo(folder.path("pipe").constData(), 0600) == 0);
  REQUIRE(mkdir(folder.path("folder").constData(), 0700) == 0);
  CHECK(folder.probe("broken").isBrokenLink());
  CHECK(folder.probe("broken").linkTarget == "nowhere");
  CHECK(folder.probe("pipe").mime.name() == u"inode/fifo"_s);
  CHECK(folder.probe("folder").isFolder());
  const FileInfo missing = folder.probe("missing");
  CHECK_FALSE(missing.exists);
  REQUIRE(missing.problem);
  CHECK(missing.problem->kind == Error::Kind::kNotFound);
}

TEST_CASE("A file that may not be read is still described") {
  if (geteuid() == 0) return;
  const Folder folder;
  folder.write("secret", "x");
  REQUIRE(chmod(folder.path("secret").constData(), 0) == 0);
  const FileInfo info = folder.probe("secret");
  CHECK(info.exists);
  REQUIRE(info.problem);
  CHECK(info.problem->kind == Error::Kind::kNoPermission);
}

TEST_CASE("Text is recognized by what is in the file") {
  const Folder folder;
  CHECK(folder.write("code.py.bak", "print('hello')\n").isText);
  CHECK(folder.write("log", "\x1b[31mred\x1b[0m\tgr\xc3\xbc\xc3\x9f\r\n").isText);
  CHECK(folder.write("cut", QByteArray(4095, 'x') + "\xc3\xbc").isText);
  CHECK(folder
            .write("utf16", QByteArray("\xff\xfe"
                                       "a\0",
                                       4))
            .isText);
  CHECK_FALSE(folder.write("zero", QByteArray("a\0", 2)).isText);
  CHECK_FALSE(folder
                  .write("bytes",
                         "abc\xff\xfe"
                         "abcdef")
                  .isText);
  CHECK_FALSE(folder.write("control", "\x01\x02 text").isText);
  CHECK_FALSE(folder.write("empty", "").isText);
}
