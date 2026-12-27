#include "viewers/other/HexDump.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace peek;
using Qt::StringLiterals::operator""_s;

TEST_CASE("Every byte is in exactly one layer") {
  const HexDump dump = HexDump::make(QByteArray("A\0\xff", 3));
  CHECK(dump.offsets == u"0000"_s);
  CHECK(dump.printable.startsWith(u"41      "_s));
  CHECK(dump.zero.startsWith(u"   00   "_s));
  CHECK(dump.other.startsWith(u"      ff"_s));
  CHECK(dump.printable.trimmed().endsWith(u'A'));
  CHECK(dump.printable.size() == dump.other.size());
}

TEST_CASE("Sixteen bytes per line") {
  CHECK(HexDump::make(QByteArray(17, 'x')).offsets == u"0000\n0010"_s);
  CHECK(HexDump::make({}).offsets.isEmpty());
}
