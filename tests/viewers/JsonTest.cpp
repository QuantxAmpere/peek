#include <catch2/catch_test_macros.hpp>

#include "Wait.hpp"
#include "viewers/json/JsonContent.hpp"

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

std::shared_ptr<const JsonRows> open(const QByteArray& text, bool isLines = false, std::size_t about = 100) {
  auto tree = JsonTree::parse(text, isLines);
  REQUIRE(tree);
  return JsonRows::open(*tree, about);
}

struct Fixture {
  JobPool jobs;
  JsonContent content{jobs};

  // The texts of a row, next to each other.
  QString row(qint64 index) {
    std::vector<RowPiece> pieces;
    content.pieces(index, {.character = 10}, pieces);
    QString text;
    for (const RowPiece& piece : pieces)
      text += (text.isEmpty() ? u""_s : u" "_s) + piece.text;
    return text;
  }

  void toggle(double index, bool all = false) {
    const auto before = content.rows();
    REQUIRE(content.toggle(index, all));
    REQUIRE(test::waitFor([&] { return content.rows() != before; }));
  }
};

}  // namespace

TEST_CASE("A JSON file as rows") {
  Fixture test;
  test.content.setRows(
      open(R"({"a": 1.10, "b": [true, null], "c": "x\ny", "big": 12345678901234567890123})"));
  REQUIRE(test.content.count() == 7);
  CHECK(test.row(0) == u"▾ { 4 }"_s);
  CHECK(test.row(1) == u"a: 1.10"_s);
  CHECK(test.row(2) == u"▾ b: [ 2 ]"_s);
  CHECK(test.row(3) == u"0: true"_s);
  CHECK(test.row(4) == u"1: null"_s);
  CHECK(test.row(5) == u"c: \"x\\ny\""_s);
  CHECK(test.row(6) == u"big: 12345678901234567890123"_s);
}

TEST_CASE("Rows open and close") {
  Fixture test;
  test.content.setRows(open(R"({"a": {"b": {"c": 1}}, "d": 2})", false, 0));
  REQUIRE(test.content.count() == 3);
  CHECK(test.row(1) == u"▸ a: { b }"_s);
  test.toggle(1);
  CHECK(test.content.count() == 4);
  CHECK(test.row(2) == u"▸ b: { c }"_s);
  test.toggle(1);
  CHECK(test.content.count() == 3);
  test.toggle(1, true);
  CHECK(test.content.count() == 5);
  CHECK(test.row(3) == u"c: 1"_s);
  CHECK(test.row(4) == u"d: 2"_s);
  test.toggle(0);
  CHECK(test.content.count() == 1);
  CHECK_FALSE(test.content.toggle(5, false));
}

TEST_CASE("Only so much is open at the beginning") {
  QByteArray text = "[";
  for (int i = 0; i < 40; ++i)
    text += (i > 0 ? "," : "") + QByteArray("[1,2,3,4,5]");
  const auto rows = open(text + "]");
  CHECK(rows->all().size() <= 100);
  CHECK(rows->all().size() > 90);
}

TEST_CASE("JSON with comments and more, and with a value on every line") {
  CHECK(JsonTree::parse("// text\n{a: 1, 'b': NaN, /* */ \"c\": [1,],}", false));
  const auto rows = open("{\"a\":1}\n\n[2]\n3\n", true);
  CHECK(rows->all().size() == 6);
}

TEST_CASE("The place of a mistake") {
  const auto tree = JsonTree::parse("{\"a\": 1,\n \"b\": x}", false);
  REQUIRE_FALSE(tree);
  CHECK(tree.error().position == 15);
  const auto lines = JsonTree::parse("1\nx\n", true);
  REQUIRE_FALSE(lines);
  CHECK(lines.error().position == 2);
}

TEST_CASE("Links, colors and long strings") {
  Fixture test;
  const QByteArray text =
      R"(["https://example.org/a", "#336699", "#33669980", ")" + QByteArray(1000, 'x') + R"("])";
  test.content.setRows(open(text));
  // "0: " begins at the fifth character: three for the depth and two for the triangle.
  CHECK(test.content.linkAt(1, 85, 10) == QUrl(u"https://example.org/a"_s));
  CHECK(test.content.linkAt(1, 20, 10).isEmpty());
  CHECK(test.content.linkAt(2, 85, 10).isEmpty());
  std::vector<RowPiece> pieces;
  test.content.pieces(2, {.character = 10}, pieces);
  CHECK(pieces.back().swatch == QColor(0x33, 0x66, 0x99));
  pieces.clear();
  test.content.pieces(3, {.character = 10}, pieces);
  CHECK(pieces.back().swatch == QColor(0x33, 0x66, 0x99, 0x80));
  CHECK(test.content.longTextAt(4).size() == 1000);
  CHECK(test.content.longTextAt(1).isEmpty());
}
