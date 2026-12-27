#include "text/LineWrap.hpp"

#include <catch2/catch_test_macros.hpp>

#include "text/LineText.hpp"

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

std::vector<QString> parts(const QString& line, int columns) {
  std::vector<int> starts = wrapLine(line, columns).starts;
  starts.push_back(static_cast<int>(line.size()));
  std::vector<QString> parts;
  for (std::size_t i = 0; i + 1 < starts.size(); ++i)
    parts.push_back(line.sliced(starts[i], starts[i + 1] - starts[i]));
  return parts;
}

}  // namespace

TEST_CASE("Long lines break between words") {
  using List = std::vector<QString>;
  CHECK(parts(u""_s, 10) == List{u""_s});
  CHECK(parts(u"short"_s, 10) == List{u"short"_s});
  CHECK(parts(u"one two three"_s, 8) == List{u"one two "_s, u"three"_s});
  CHECK(parts(u"one two  three"_s, 7) == List{u"one two  "_s, u"three"_s});
  CHECK(parts(u"abcdefghijkl"_s, 5) == List{u"abcde"_s, u"fghij"_s, u"kl"_s});
  CHECK(parts(u"a bcdefghijk"_s, 5) == List{u"a "_s, u"bcdef"_s, u"ghijk"_s});
  // A sign can be as wide as two letters, or two characters long.
  CHECK(parts(u"漢字漢字"_s, 5) == List{u"漢字"_s, u"漢字"_s});
  CHECK(parts(u"😀😀"_s, 3) == List{u"😀"_s, u"😀"_s});
}

TEST_CASE("The other parts are indented like the line") {
  const WrappedLine line = wrapLine(u"    one two three", 12);
  CHECK(line.indent == 4);
  CHECK(line.starts == std::vector<int>{0, 12});
  CHECK(wrapLine(u"            one two", 10).indent == 5);
  // Only spaces.
  CHECK(wrapLine(u"                         ", 10).starts.size() == 1);
}

TEST_CASE("Rows of the window and lines of the file") {
  const TextFile file("one\n\tone two three four\n\nend");
  const LineRows rows(file, 12, {});
  CHECK(rows.count() == 6);
  CHECK(rows.rowOf(0) == 0);
  CHECK(rows.rowOf(1) == 1);
  CHECK(rows.rowOf(2) == 4);
  CHECK(rows.rowOf(3) == 5);
  CHECK(rows.lineOf(0) == 0);
  CHECK(rows.lineOf(1) == 1);
  CHECK(rows.lineOf(3) == 1);
  CHECK(rows.lineOf(4) == 2);
  CHECK(rows.lineOf(5) == 3);
}
