#include "Json.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace peek_thunar;

TEST_CASE("Messages of the daemon are understood") {
  const auto object = json::parse(R"({"type":"move","view":12,"dx":-1,"dy":0,"new":null})");
  REQUIRE(object);
  CHECK(json::stringAt(*object, "type") == "move");
  CHECK(json::numberAt(*object, "view") == 12);
  CHECK(json::numberAt(*object, "dx") == -1);
  CHECK(json::numberAt(*object, "missing") == 0);
  CHECK(json::stringAt(*object, "view").empty());
}

TEST_CASE("Quoted text can be read back") {
  const std::string text = "file:///a\"b\\c";
  const auto object = json::parse(R"({"uri": )" + json::quote(text) + " }");
  REQUIRE(object);
  CHECK(json::stringAt(*object, "uri") == text);
  CHECK(json::quote("\n") == "\"\\u000a\"");
}

TEST_CASE("Broken messages are refused") {
  for (const char* text :
       {"", "{", "[]", R"({"a"})", R"({"a":})", R"({"a":"b)", R"({"a":1)", R"({"a":{}})"}) {
    CAPTURE(text);
    CHECK_FALSE(json::parse(text));
  }
}
