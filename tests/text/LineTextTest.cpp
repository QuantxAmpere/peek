#include "text/LineText.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace peek;

namespace {

const TextStyle kRed{.ink = codeInk(1)};

}  // namespace

TEST_CASE("Tabs go to the next fourth column") {
  CHECK(showLine("\tx", {}).text == QStringLiteral("    x"));
  CHECK(showLine("ab\tx", {}).text == QStringLiteral("ab  x"));
}

TEST_CASE("Styles are found again in characters") {
  // An ü has two bytes, an emoji four, and two characters in UTF-16.
  const LineText line = showLine("\tü🎉ab", {{.start = 3, .length = 5, .style = kRed}});
  REQUIRE(line.text == QStringLiteral("    ü🎉ab"));
  REQUIRE(line.spans.size() == 1);
  CHECK(line.spans[0] == TextSpan{.start = 5, .length = 3, .style = kRed});
}

TEST_CASE("A style up to the end of the line") {
  const LineText line = showLine("äb", {{.start = 2, .length = 1, .style = kRed}});
  REQUIRE(line.spans.size() == 1);
  CHECK(line.spans[0] == TextSpan{.start = 1, .length = 1, .style = kRed});
}

TEST_CASE("What cannot be seen gets a sign") {
  CHECK(showLine(QByteArrayView("a\x1b[0m", 5), {}).text == QStringLiteral("a\u241b[0m"));
}

TEST_CASE("Very long lines are cut") {
  CHECK(showLine(QByteArray(1'000'000, 'x'), {}).text.size() == LineText::kMost);
  CHECK(showLine(QByteArray(1'000'000, '\t'), {}).text.size() >= LineText::kMost);
}
