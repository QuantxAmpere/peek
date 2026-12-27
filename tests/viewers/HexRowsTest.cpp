#include "viewers/other/HexRows.hpp"

#include <QFile>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>

#include "Wait.hpp"
#include "core/FileUri.hpp"

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

struct Fixture {
  explicit Fixture(const QByteArray& content) {
    QFile file(folder.filePath(u"file"_s));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(content);
    file.close();
    info = probeFile(uriFromPath(QFile::encodeName(file.fileName())));
  }

  static std::vector<RowPiece> row(HexRows& rows, qint64 index) {
    std::vector<RowPiece> pieces;
    rows.pieces(index, RowMetrics{}, pieces);
    return pieces;
  }

  QTemporaryDir folder;
  FileInfo info;
  JobPool jobs;
};

}  // namespace

TEST_CASE("Bytes as hex and as text") {
  Fixture file(QByteArray("Az\0\xff\xfe 0123456789xy", 18));
  HexRows rows(file.jobs, file.info);
  REQUIRE(rows.count() == 2);
  const auto first = Fixture::row(rows, 0);
  REQUIRE(first.size() == 2);
  CHECK(first[0].text == u"0000"_s);
  CHECK(first[1].text == u"41 7a 00 ff fe 20 30 31  32 33 34 35 36 37 38 39   Az··· 0123456789"_s);
  CHECK(rows.columns() == 4 + 3 + first[1].text.size());
  // The zero, and then the two that are no text either; once in hex and once in the text.
  CHECK(first[1].spans == std::vector<TextSpan>{{.start = 6, .length = 2, .style = {.ink = Ink::kTextDim}},
                                                {.start = 9, .length = 5, .style = {.ink = Ink::kAccent}},
                                                {.start = 53, .length = 1, .style = {.ink = Ink::kTextDim}},
                                                {.start = 54, .length = 2, .style = {.ink = Ink::kAccent}}});
  // A letter between two zeros keeps its color.
  Fixture letter(QByteArray("\0a\0", 3));
  HexRows other(letter.jobs, letter.info);
  CHECK(Fixture::row(other, 0)[1].spans.size() == 4);
  CHECK(Fixture::row(rows, 1)[1].text.trimmed() == u"78 79"_s + QString(46, u' ') + u"xy"_s);
}

TEST_CASE("The rest of a large file is read when it is looked at") {
  QByteArray content(5'000'000, 'a');
  content[4'999'999] = 'z';
  Fixture file(content);
  HexRows rows(file.jobs, file.info);
  CHECK(rows.count() == 312'500);
  CHECK(Fixture::row(rows, 0).size() == 2);  // came with the information about the file
  CHECK(rows.memoryCost() == 0);
  qint64 changed = 0;
  QObject::connect(&rows, &RowProvider::rowsChanged, &rows, [&](qint64 from, qint64 to) {
    if (from <= 312'499 && to > 312'499) ++changed;
  });
  CHECK(Fixture::row(rows, 312'499).size() == 1);  // its address is there at once
  REQUIRE(test::waitFor([&] { return changed == 1; }));
  const auto last = Fixture::row(rows, 312'499);
  REQUIRE(last.size() == 2);
  CHECK(last[0].text == u"4c4b30"_s);
  CHECK(last[1].text.endsWith(u"aaaaaaaaaaaaaaaz"_s));
}

TEST_CASE("A file that has become shorter") {
  Fixture file(QByteArray(100'000, 'a'));
  HexRows rows(file.jobs, file.info);
  REQUIRE(QFile::resize(QFile::decodeName(file.info.path), 80'000));
  qint64 changed = 0;
  QObject::connect(&rows, &RowProvider::rowsChanged, &rows, [&] { ++changed; });
  Fixture::row(rows, 6000);
  REQUIRE(test::waitFor([&] { return changed > 0; }));
  CHECK(Fixture::row(rows, 4999).size() == 2);
  CHECK(Fixture::row(rows, 6000).size() == 1);
}
