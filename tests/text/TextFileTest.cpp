#include "text/TextFile.hpp"

#include <QFile>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

struct Folder {
  QTemporaryDir folder;

  QByteArray write(const QByteArray& content) const {
    QFile file(folder.filePath(u"file"_s));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(content);
    return QFile::encodeName(file.fileName());
  }
};

}  // namespace

TEST_CASE("Lines of a text") {
  const TextFile file("one\r\n\nthree");
  REQUIRE(file.lineCount() == 3);
  CHECK(file.line(0) == "one");
  CHECK(file.line(1).empty());
  CHECK(file.line(2) == "three");
  CHECK(file.longestLine() == 5);
  CHECK(file.lineAt(0) == 0);
  CHECK(file.lineAt(5) == 1);
  CHECK(file.lineAt(100) == 2);
}

TEST_CASE("A line break at the end does not start another line") {
  CHECK(TextFile("one\n").lineCount() == 1);
  CHECK(TextFile("").lineCount() == 1);
}

TEST_CASE("Encodings") {
  QString encoding;
  CHECK(toUtf8("\xef\xbb\xbf"
               "gr\xc3\xbc\xc3\x9f",
               encoding) == "gr\xc3\xbc\xc3\x9f");
  CHECK(encoding.isEmpty());
  CHECK(toUtf8(QByteArray("\xff\xfe"
                          "a\0\xfc\0",
                          6),
               encoding) == "a\xc3\xbc");
  CHECK(encoding == u"UTF-16"_s);
  CHECK(toUtf8("5 \x80 \x96 gr\xfc\xdf", encoding) == QByteArray("5 € – grüß"));
  CHECK(encoding == u"Windows-1252"_s);
}

TEST_CASE("The beginning of a long file comes first and ends with a line") {
  const Folder folder;
  QByteArray content;
  while (content.size() < 1'000'000)
    content += "a line of text\n";
  std::vector<std::shared_ptr<const TextFile>> published;
  const auto file =
      loadText({.path = folder.write(content)}, {},
               [&](std::shared_ptr<const TextFile> beginning) { published.push_back(std::move(beginning)); });
  REQUIRE(file);
  CHECK((*file)->data() == content);
  CHECK_FALSE((*file)->isCut());
  REQUIRE(published.size() == 1);
  CHECK(published[0]->isCut());
  CHECK(published[0]->data().endsWith("text\n"));
  CHECK(content.startsWith(published[0]->data()));
}

TEST_CASE("No more than what was asked for") {
  const Folder folder;
  const auto file =
      loadText({.path = folder.write("one\ntwo\nthree\n"), .most = 10}, {}, [](const auto& /*beginning*/) {});
  REQUIRE(file);
  CHECK((*file)->data() == "one\ntwo\n");
  CHECK((*file)->isCut());
}

TEST_CASE("Files that are no texts") {
  const Folder folder;
  CHECK_FALSE(loadText({.path = folder.write(QByteArray("a\0b", 3))}, {}, [](const auto& /*beginning*/) {}));
  CHECK_FALSE(loadText({.path = "/nothing/here"}, {}, [](const auto& /*beginning*/) {}));
}

TEST_CASE("Bytes that are no text are an error, or stay what they are") {
  const Folder folder;
  const QByteArray content = QByteArray(
                                 "\x7f"
                                 "ELF\0\r\n\xff",
                                 8) +
                             QByteArray(10'000, 'x');
  const QByteArray path = folder.write(content);
  CHECK_FALSE(loadText({.path = path}, {}, [](const auto&) {}));
  const auto file = loadText({.path = path, .takesBytes = true}, {}, [](const auto&) {});
  REQUIRE(file);
  CHECK((*file)->isBinary());
  CHECK((*file)->data() == content);
  // A line that is very long goes on in the next one, and nothing of it is lost.
  REQUIRE((*file)->lineCount() == 4);
  CHECK((*file)->line(0) == QByteArrayView("\x7f"
                                           "ELF\0\r",
                                           6));
  CHECK((*file)->line(1).size() == 4096);
  CHECK((*file)->line(2).size() == 4096);
  CHECK((*file)->line(3).size() == 1809);
}
