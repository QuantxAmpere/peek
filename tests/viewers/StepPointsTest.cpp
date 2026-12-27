#include <QFile>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>

#include "viewers/mesh/NearestEdge.hpp"
#include "viewers/mesh/StepPoints.hpp"

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

std::vector<CloudPoint> scan(const QByteArray& content) {
  const QTemporaryDir folder;
  QFile file(folder.filePath(u"test.step"_s));
  REQUIRE(file.open(QIODevice::WriteOnly));
  file.write(content);
  file.close();
  std::vector<CloudPoint> all;
  StepPoints::scan(QFile::encodeName(file.fileName()), {},
                   [&all](Cloud cloud) { all.insert(all.end(), cloud.points.begin(), cloud.points.end()); });
  return all;
}

}  // namespace

TEST_CASE("Points of a STEP file are read however they are written") {
  CHECK(StepPoints::parse("'',(1.,2.5E1,-3.))") == QVector3D(1, 25, -3));
  CHECK(StepPoints::parse("'a (b), ''c''' , ( +1.0 ,\r\n 2., 3.E-1 ));") == QVector3D(1, 2, 0.3F));
  CHECK_FALSE(StepPoints::parse("'',(1.,2.))"));
  CHECK_FALSE(StepPoints::parse("'',(1.,2.,"));
  CHECK_FALSE(StepPoints::parse("'"));
  CHECK_FALSE(StepPoints::parse("''"));
  CHECK_FALSE(StepPoints::parse(""));
  CHECK_FALSE(StepPoints::parse("$,(a,b,c)"));
}

TEST_CASE("Units of a STEP file") {
  CHECK(StepPoints::unitIn("SI_UNIT(.MILLI.,.METRE.)") == 1);
  CHECK(StepPoints::unitIn("SI_UNIT($,.METRE.)") == 1000);
  // An inch is defined by millimeters.
  CHECK(StepPoints::unitIn("SI_UNIT(.MILLI.,.METRE.) CONVERSION_BASED_UNIT('INCH',#3)") == 25.4F);
  CHECK_FALSE(StepPoints::unitIn("SI_UNIT($,.RADIAN.)"));
}

TEST_CASE("The points of a whole file") {
  const QByteArray head = "ISO-10303-21;\n#1=(LENGTH_UNIT()NAMED_UNIT(*)SI_UNIT(.CENTI.,.METRE.));\n";
  SECTION("in the unit of the file, without those in a plane") {
    const auto points = scan(head +
                             "#2=CARTESIAN_POINT('',(1.,2.,3.));\n#3=CARTESIAN_POINT('',(1.,2.));\n"
                             "#4 = CARTESIAN_POINT ( 'x', ( 4., 5., 6. ) );\n#5=CARTESIAN_POINT");
    REQUIRE(points.size() == 2);
    CHECK(points[0].from == QVector3D(10, 20, 30));
    CHECK(points[1].from == QVector3D(40, 50, 60));
  }
  SECTION("also where a part of the file ends in the middle of one") {
    QByteArray content = head;
    int count = 0;
    while (content.size() < 9'000'000) {
      content += "#2=CARTESIAN_POINT('" + QByteArray(count % 97, 'x') + "',(" + QByteArray::number(count) +
                 ".,0.,0.));\n";
      ++count;
    }
    const auto points = scan(content);
    REQUIRE(points.size() == static_cast<std::size_t>(count));
    for (std::size_t i = 0; i < points.size(); ++i)
      if (points[i].from.x() != static_cast<float>(i) * 10) FAIL("wrong at " << i);
  }
  SECTION("and never too many") {
    QByteArray content = head;
    for (int i = 0; i < 500'000; ++i)
      content += "#2=CARTESIAN_POINT('',(1.,2.,3.));\n";
    const auto points = scan(content);
    CHECK(points.size() <= StepPoints::kMost);
    CHECK(points.size() > StepPoints::kMost / 2);
  }
}

TEST_CASE("A point far away from all others does not count for the size") {
  std::vector<CloudPoint> points;
  for (int i = 0; i <= 1000; ++i)
    points.push_back({.from = {static_cast<float>(i % 101), 0, 5}, .to = {}});
  points.push_back({.from = {1e6F, -1e6F, 0}, .to = {}});
  const Bounds bounds = StepPoints::boundsOf(points);
  CHECK(bounds.low.x() < 5);
  CHECK(bounds.high.x() > 95);
  CHECK(bounds.high.x() <= 100);
  CHECK(bounds.low.y() == 0);
  CHECK(StepPoints::boundsOf({points.front()}).low == points.front().from);
  CHECK(StepPoints::boundsOf({}).isEmpty());
}

TEST_CASE("The nearest edge is found") {
  const std::vector<QVector3D> edges = {{0, 0, 0}, {100, 0, 0}, {0, 50, 0}, {100, 50, 0}};
  const NearestEdge nearest(edges);
  const auto isNear = [](QVector3D a, QVector3D b) { return (a - b).length() < 1; };
  CHECK(isNear(nearest.to({30, 10, 5}), {30, 0, 0}));
  CHECK(isNear(nearest.to({70, 40, -5}), {70, 50, 0}));
  CHECK(NearestEdge({}).to({1, 2, 3}) == QVector3D(1, 2, 3));

  const auto cloud =
      std::make_shared<const Cloud>(Cloud{.points = {{.from = {30, 10, 5}, .to = {}}}, .bounds = {}});
  const Cloud settled = NearestEdge::settle({cloud, cloud}, edges, {});
  REQUIRE(settled.points.size() == 2);
  CHECK(settled.points[1].from == QVector3D(30, 10, 5));
  CHECK(isNear(settled.points[1].to, {30, 0, 0}));
}
