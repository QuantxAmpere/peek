#include "core/FileUri.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace peek;

TEST_CASE("A path and its URI belong together, whatever the bytes are") {
  for (const QByteArray path :
       {"/a/b.txt", "/with space/#1?.txt", "/percent%20.txt", "/\xff\xfe.bin", "/ü/(x)&'y'.txt"}) {
    CAPTURE(path.toStdString());
    CHECK(pathFromUri(uriFromPath(path)) == path);
  }
}

TEST_CASE("URIs are written like GLib writes them") {
  CHECK(uriFromPath("/a b/\xc3\xa4#(1)&'x'~.txt") == "file:///a%20b/%C3%A4%23(1)&'x'~.txt");
}

TEST_CASE("Only local files have a path") {
  CHECK_FALSE(pathFromUri("trash:///a"));
  CHECK_FALSE(pathFromUri("file://"));
  CHECK_FALSE(pathFromUri("file:///a%00b"));
  CHECK(pathFromUri("file://host/a") == "/a");
}

TEST_CASE("The name for display is the last part") {
  CHECK(displayName("file:///a/b%20c.txt") == QStringLiteral("b c.txt"));
  CHECK(displayName("file:///a/folder/") == QStringLiteral("folder"));
  CHECK_FALSE(displayName("file:///").isEmpty());
}
