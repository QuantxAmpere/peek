#include "text/LuaPattern.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace peek;

namespace {

bool matches(const char* pattern, const char* text) {
  const QRegularExpression expression = fromLuaPattern(pattern);
  REQUIRE(expression.isValid());
  return expression.match(QString::fromUtf8(text)).hasMatch();
}

}  // namespace

// The patterns are from the queries of nvim-treesitter.
TEST_CASE("Lua patterns") {
  CHECK(matches("^[A-Z][A-Z_0-9]+$", "MAX_SIZE"));
  CHECK_FALSE(matches("^[A-Z][A-Z_0-9]+$", "Max"));
  CHECK(matches("^%u", "Upper"));
  CHECK_FALSE(matches("^%u", "lower"));
  CHECK(matches("^@[%a_][%a%d_]*$", "@name_1"));
  CHECK(matches("^/[*][*][^*].*[*]/$", "/** text */"));
  CHECK_FALSE(matches("^/[*][*][^*].*[*]/$", "/* text */"));
  CHECK(matches("^///[^/]", "/// text"));
  CHECK(matches("^%-%-%-", "--- text"));
  CHECK(matches("^#!/", "#!/bin/sh"));
  CHECK(matches("%slang%s*=", "<script lang = \"ts\">"));
  CHECK_FALSE(matches("%slang%s*=", "<script>"));
}

TEST_CASE("A dash after something takes as little as possible") {
  CHECK(fromLuaPattern("a.-b").match(QStringLiteral("a1b2b")).captured() == QStringLiteral("a1b"));
}

TEST_CASE("Upper case classes are the opposite, also in sets") {
  CHECK(matches("^%D+$", "abc"));
  CHECK_FALSE(matches("%D", "123"));
  CHECK(matches("^[%W_]$", "_"));
  CHECK_FALSE(matches("^[%W_]$", "a"));
}

TEST_CASE("What is special in regular expressions only is itself") {
  CHECK(matches("^{|}$", "{|}"));
  CHECK(matches("^\\d$", "\\d"));
  CHECK(matches("^[]]$", "]"));
  CHECK(matches("100%%", "100%"));
}
