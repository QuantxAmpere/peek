#include <QFile>
#include <QTemporaryDir>
#include <algorithm>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <numbers>

#include "mesh/MeshFile.hpp"
#include "worker/CadConverter.hpp"

using namespace peek;
using Catch::Approx;
using Qt::StringLiterals::operator""_s;

namespace {

Result<Mesh> convert(const QByteArray& path) {
  const QTemporaryDir folder;
  const QString output = folder.filePath(u"out.mesh"_s);
  if (const auto done = CadConverter::convert(path, output); !done) return std::unexpected(done.error());
  return MeshFile::open(output);
}

}  // namespace

TEST_CASE("A STEP file becomes a mesh with edges and faces") {
  const auto mesh = convert(PEEK_TEST_DATA "/pin.step");
  REQUIRE(mesh);
  CHECK((mesh->bounds.low - QVector3D(0, 0, 0)).length() < 0.01F);
  CHECK((mesh->bounds.high - QVector3D(20, 20, 30)).length() < 0.01F);
  CHECK(mesh->parts == 2);
  CHECK(mesh->faces.size() == 9);
  CHECK(mesh->volume == Approx(4000 + (std::numbers::pi * 9 * 20)).epsilon(0.02));
  CHECK(std::ranges::count_if(mesh->faces, [](const MeshFace& face) { return face.diameter == 6; }) == 1);
  // 12 straight ones and two circles, but not the line where the cylinder closes.
  CHECK(mesh->edges.size() > 24);
  const auto count = [&mesh](double length, float diameter) { return std::ranges::count_if(mesh->curves, [=](const MeshEdge& edge) { return edge.length == Approx(length) && edge.diameter == diameter; }); };
  CHECK(mesh->curves.size() == 14);
  CHECK(count(20, 0) == 8);
  CHECK(count(10, 0) == 4);
  CHECK(count(6 * std::numbers::pi, 6) == 2);
  CHECK(std::ranges::none_of(mesh->edges, [](QVector3D point) { return point.z() > 10.1F && point.z() < 29.9F; }));
}

TEST_CASE("What is no CAD file is an error") {
  const QTemporaryDir folder;
  for (const auto& [name, content] : {std::pair{u"a.step"_s, QByteArray("ISO-10303-21;\nHEADER;\nENDSEC;\nDATA;\n#1=CART")}, std::pair{u"b.step"_s, QByteArray()},
                                      std::pair{u"c.brep"_s, QByteArray("DBRep_DrawableShape\n\nCASCADE Topology V1")}, std::pair{u"d.igs"_s, QByteArray(QByteArray(72, ' ') + "S      1\n")}}) {
    QFile file(folder.filePath(name));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(content);
    file.close();
    INFO(name.toStdString());
    CHECK_FALSE(convert(QFile::encodeName(file.fileName())));
  }
}
