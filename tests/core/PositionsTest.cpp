#include "core/Positions.hpp"

#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>

using namespace peek;
using Qt::StringLiterals::operator""_s;

TEST_CASE("Places are remembered by path, across starts") {
  const QTemporaryDir folder;
  const QString path = folder.filePath(u"positions.json"_s);
  JobPool jobs;
  const QByteArray file = "/tmp/Übung \xff.pdf";
  {
    Positions positions(jobs, path);
    CHECK(positions.find(file).isEmpty());
    positions.remember(file, {{u"page"_s, 3}});
  }
  const Positions again(jobs, path);
  CHECK(again.find(file) == QJsonObject{{u"page"_s, 3}});
}

TEST_CASE("Only the newest 500 places are kept") {
  const QTemporaryDir folder;
  JobPool jobs;
  Positions positions(jobs, folder.filePath(u"positions.json"_s));
  positions.remember("first", {{u"page"_s, 1}});
  for (int i = 0; i < 600; ++i)
    positions.remember("file" + QByteArray::number(i), {{u"page"_s, i}});
  int kept = 0;
  for (int i = 0; i < 600; ++i)
    kept += positions.find("file" + QByteArray::number(i)).isEmpty() ? 0 : 1;
  CHECK(kept >= 499);
  CHECK(kept <= 500);
  CHECK_FALSE(positions.find("file599").isEmpty());
}
