#include "viewers/csv/CsvFile.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace peek;
using Row = CsvFile::Row;
using Qt::StringLiterals::operator""_s;

namespace {

std::shared_ptr<const CsvFile> read(const QByteArray& text) {
  return CsvFile::index({.utf8 = text, .encoding = {}}, CsvFile::guess(text), {});
}

}  // namespace

TEST_CASE("A table with a header") {
  const auto file = read("name,number\r\none,1\r\ntwo,2\r\n");
  CHECK(file->header() == Row{u"name"_s, u"number"_s});
  REQUIRE(file->rowCount() == 2);
  CHECK(file->row(0) == Row{u"one"_s, u"1"_s});
  CHECK(file->row(1) == Row{u"two"_s, u"2"_s});
  CHECK(file->row(2).empty());
}

TEST_CASE("Quotes, also around line breaks and separators") {
  const auto file = read("a,b\n\"x, y\",\"line\nbreak\"\n\"say \"\"hi\"\"\",\n");
  REQUIRE(file->rowCount() == 2);
  CHECK(file->row(0) == Row{u"x, y"_s, u"line\nbreak"_s});
  CHECK(file->row(1) == Row{u"say \"hi\""_s, u""_s});
}

TEST_CASE("A quote that never ends") {
  const auto file = read("a,b\n\"x,1\ny,2\n");
  REQUIRE(file->rowCount() == 1);
  CHECK(file->row(0).size() == 1);
}

TEST_CASE("Separators") {
  CHECK(CsvFile::guess("a;b\n1,5;2\n3,5;4\n").separator == ';');
  CHECK(CsvFile::guess("a\tb\n1\t2\n").separator == '\t');
  CHECK(CsvFile::guess("a|b\n1|2\n").separator == '|');
  CHECK(CsvFile::guess("a,b\n\"1;2;3\",2\n").separator == ',');
}

TEST_CASE("Rows of different lengths, and only one column") {
  const auto file = read("a,b,c\n1\n1,2,3,4\n");
  CHECK(file->row(0) == Row{u"1"_s});
  CHECK(file->row(1).size() == 4);
  const auto single = read("one\ntwo\n");
  CHECK(single->rowCount() == 1);
  CHECK(single->row(0) == Row{u"two"_s});
}

TEST_CASE("No header if there are numbers in it") {
  CHECK_FALSE(CsvFile::guess("a,1\nb,2\n").hasHeader);
  CHECK_FALSE(CsvFile::guess("a,\nb,2\n").hasHeader);
  CHECK(read("")->rowCount() == 0);
}

TEST_CASE("Rows far behind the beginning") {
  QByteArray text = "number,text\n";
  for (int i = 0; i < 1000; ++i)
    text += QByteArray::number(i) + (i % 3 == 0 ? ",\"two\nlines\"\n" : ",one\n");
  const auto file = read(text);
  REQUIRE(file->rowCount() == 1000);
  for (const int i : {0, 254, 255, 256, 511, 999})
    CHECK(file->row(i)[0] == QString::number(i));
}

TEST_CASE("Numbers") {
  for (const auto& text : {u"1"_s, u"-1.5"_s, u"1,234.50"_s, u"12 %"_s, u"1e-5"_s, u" 3 "_s})
    CHECK(CsvFile::isNumber(text));
  for (const auto& text : {u""_s, u"-"_s, u"a1"_s, u"2026-12-27"_s, u"1e"_s})
    CHECK_FALSE(CsvFile::isNumber(text));
}
