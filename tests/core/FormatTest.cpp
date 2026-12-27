#include "core/Format.hpp"

#include <sys/stat.h>
#include <catch2/catch_test_macros.hpp>

using namespace peek;
using Qt::StringLiterals::operator""_s;

TEST_CASE("Sizes have at most three digits") {
  CHECK(formatSize(0) == u"0 bytes"_s);
  CHECK(formatSize(1) == u"1 byte"_s);
  CHECK(formatSize(999) == u"999 bytes"_s);
  CHECK(formatSize(1000) == u"1.0 kB"_s);
  CHECK(formatSize(2'412'345) == u"2.4 MB"_s);
  CHECK(formatSize(999'950) == u"1.0 MB"_s);
  CHECK(formatSize(123'456'789) == u"123 MB"_s);
  CHECK(formatSizeExact(2'412'345) == u"2,412,345 bytes"_s);
}

TEST_CASE("Permissions show the special bits") {
  CHECK(formatPermissions(0755) == u"rwxr-xr-x"_s);
  CHECK(formatPermissions(S_ISUID | 0755) == u"rwsr-xr-x"_s);
  CHECK(formatPermissions(S_ISVTX | 0776) == u"rwxrwxrwT"_s);
  CHECK(formatMode(S_ISUID | 0755) == u"4755"_s);
  CHECK(formatMode(04) == u"004"_s);
}
