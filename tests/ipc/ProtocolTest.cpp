#include "ipc/Protocol.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace peek::ipc;
using Qt::StringLiterals::operator""_L1;

TEST_CASE("A preview survives the way through the socket") {
  const Preview sent{.view = 7, .uris = {"file:///a%20b", "file:///c"}, .timeNs = 279'453'717'657'112};
  const auto parsed = parse(encode(sent).trimmed());
  REQUIRE(parsed);
  const auto* preview = std::get_if<Preview>(&*parsed);
  REQUIRE(preview != nullptr);
  CHECK(preview->view == 7);
  CHECK(preview->uris == sent.uris);
  CHECK(preview->timeNs == sent.timeNs);
}

TEST_CASE("The command line has no view") {
  const auto parsed = parse(encode(Preview{.view = {}, .uris = {"file:///a"}, .timeNs = 1}));
  REQUIRE(parsed);
  CHECK_FALSE(std::get<Preview>(*parsed).view);
}

TEST_CASE("A place that cannot be is none") {
  for (const QByteArray place : {"", R"(,"index":13,"count":13)", R"(,"index":-1,"count":13)", R"(,"count":13)", R"(,"index":"1","count":"2")"}) {
    CAPTURE(place.toStdString());
    const auto parsed = parse(R"({"type":"selection","view":1,"uris":["file:///a"])" + place + "}");
    REQUIRE(parsed);
    CHECK(std::get<Selection>(*parsed).place == Place());
  }
}

TEST_CASE("Unknown and broken messages are ignored") {
  for (const QByteArray line : {"", "[]", "{", R"({"type":"dance"})", R"({"type":"selection"})", R"({"type":"gone","view":-1})", R"({"type":"preview","view":1,"uris":[]})", R"({"type":"preview","uris":"x"})"}) {
    CAPTURE(line.toStdString());
    CHECK_FALSE(parse(line));
  }
  CHECK(parse(R"({"type":"gone","view":1,"new":true})"));
}

TEST_CASE("Lines are put together again") {
  LineReader reader;
  CHECK(reader.feed("one\ntw") == QList<QByteArray>{"one"});
  CHECK(reader.feed("o\n\nthree\n") == QList<QByteArray>{"two", "", "three"});
}

TEST_CASE("A line that is too long ends the connection") {
  LineReader reader;
  CHECK(reader.feed(QByteArray(kMaxLine, 'x')));
  CHECK_FALSE(reader.feed("y"));
}
