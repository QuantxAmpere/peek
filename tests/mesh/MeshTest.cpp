#include <QFile>
#include <QTemporaryDir>
#include <array>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <limits>

#include "mesh/MeshFile.hpp"
#include "mesh/StlReader.hpp"

using namespace peek;
using Catch::Approx;
using Qt::StringLiterals::operator""_s;

namespace {

using Triangle = std::array<QVector3D, 3>;

// A box from 0 to its size: 12 triangles that look outward.
std::vector<Triangle> box(float x, float y, float z) {
  const auto corner = [&](unsigned int i) { return QVector3D((i & 1U) != 0 ? x : 0, (i & 2U) != 0 ? y : 0, (i & 4U) != 0 ? z : 0); };
  std::vector<Triangle> all;
  constexpr std::array<std::array<unsigned int, 4>, 6> kSides = {{{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}}};
  for (const auto& side : kSides) {
    all.push_back({corner(side[0]), corner(side[1]), corner(side[2])});
    all.push_back({corner(side[0]), corner(side[2]), corner(side[3])});
  }
  return all;
}

QByteArray binary(const std::vector<Triangle>& triangles, const QByteArray& title = "test") {
  QByteArray data = title.leftJustified(80, ' ', true);
  const auto count = static_cast<quint32>(triangles.size());
  data.append(reinterpret_cast<const char*>(&count), sizeof(count));
  for (const Triangle& triangle : triangles) {
    data.append(12, '\0');
    for (const QVector3D& corner : triangle) {
      for (const float value : {corner.x(), corner.y(), corner.z()})
        data.append(reinterpret_cast<const char*>(&value), sizeof(value));
    }
    data.append(2, '\0');
  }
  return data;
}

QByteArray number(float value) {
  return QByteArray::number(static_cast<double>(value), 'e', 6);
}

QByteArray text(const std::vector<Triangle>& triangles) {
  QByteArray data = "solid outer test\n";
  for (const Triangle& triangle : triangles) {
    data += "facet normal 0 0 0\n  outer loop\n";
    for (const QVector3D& corner : triangle)
      data += "    vertex " + number(corner.x()) + " +" + number(corner.y()) + "\t" + number(corner.z()) + "\r\n";
    data += "  endloop\nendfacet\n";
  }
  return data + "endsolid outer test\n";
}

Result<Mesh> readData(const QByteArray& data) {
  const QTemporaryDir folder;
  QFile file(folder.filePath(u"test.stl"_s));
  REQUIRE(file.open(QIODevice::WriteOnly));
  file.write(data);
  file.close();
  return readStl(QFile::encodeName(file.fileName()), {});
}

void checkBox(const Result<Mesh>& mesh) {
  REQUIRE(mesh);
  CHECK(mesh->triangles() == 12);
  CHECK(mesh->bounds.low == QVector3D(0, 0, 0));
  CHECK(mesh->bounds.high == QVector3D(10, 20, 30));
  CHECK(mesh->volume == Approx(6000));
  CHECK(mesh->surface == Approx(2200));
  CHECK(mesh->isClosed);
}

}  // namespace

TEST_CASE("Binary STL files are measured") {
  checkBox(readData(binary(box(10, 20, 30))));
}

TEST_CASE("The size decides whether an STL file is binary") {
  checkBox(readData(binary(box(10, 20, 30), "solid made by something else")));
}

TEST_CASE("Text STL files are read however they are written") {
  checkBox(readData(text(box(10, 20, 30))));
  checkBox(readData(text(box(10, 20, 30)).toUpper()));
}

TEST_CASE("Text STL files are the same whatever part a facet begins in") {
  std::vector<Triangle> many;
  for (int i = 0; i < 40'000; ++i) {
    const auto x = static_cast<float>(i);
    many.emplace_back(Triangle{QVector3D(x, 0, 0), QVector3D(x + 1, 0, 0), QVector3D(x, 1, 0)});
  }
  const Result<Mesh> mesh = readData(text(many));
  REQUIRE(mesh);
  CHECK(mesh->triangles() == 40'000);
  CHECK(mesh->surface == Approx(20'000));
}

TEST_CASE("A hole is found") {
  std::vector<Triangle> open = box(10, 20, 30);
  open.pop_back();
  const Result<Mesh> mesh = readData(binary(open));
  REQUIRE(mesh);
  CHECK_FALSE(mesh->isClosed);
}

TEST_CASE("A box with some triangles turned around is still closed") {
  std::vector<Triangle> turned = box(10, 20, 30);
  std::swap(turned[3][0], turned[3][1]);
  CHECK(readData(binary(turned))->isClosed);
}

TEST_CASE("Damaged STL files do no harm") {
  const QByteArray data = binary(box(10, 20, 30));
  CHECK_FALSE(readData({}));
  CHECK_FALSE(readData(data.first(60)));
  CHECK_FALSE(readData(data.first(84)));
  CHECK_FALSE(readData("solid nothing\nendsolid nothing\n"));
  CHECK_FALSE(readData("solid cut\nfacet normal 0 0 1\nouter loop\nvertex 1 2"));

  const Result<Mesh> cut = readData(data.first(84 + 50 * 5 + 7));
  REQUIRE(cut);
  CHECK(cut->triangles() == 5);

  std::vector<Triangle> strange = box(10, 20, 30);
  const Triangle nonsense = {QVector3D(std::numeric_limits<float>::quiet_NaN(), 0, 0), QVector3D(1e30F, 0, 0), QVector3D()};
  strange.push_back(nonsense);
  const Result<Mesh> mesh = readData(binary(strange));
  REQUIRE(mesh);
  CHECK(mesh->bounds.high == QVector3D(10, 20, 30));
}

TEST_CASE("Normals survive being packed") {
  for (const QVector3D direction : {QVector3D(0, 0, 1), QVector3D(0, 0, -1), QVector3D(1, 0, 0), QVector3D(0, -1, 0), QVector3D(1, 2, 3), QVector3D(-3, 1, -2), QVector3D(-1, -1, -1)}) {
    const QVector3D back = unpackNormal(packNormal(direction * 7));
    CHECK((back - direction.normalized()).length() < 0.001F);
  }
  CHECK(unpackNormal(packNormal({0, 0, 0})) == QVector3D(0, 0, 1));
}

TEST_CASE("A mesh is the same after it was in a file") {
  const QTemporaryDir folder;
  const QString path = folder.filePath(u"mesh"_s);
  Mesh mesh = *readData(binary(box(10, 20, 30)));
  const std::vector<QRgb> colors(mesh.vertices.size(), qRgb(1, 2, 3));
  const std::vector<QVector3D> edges = {{0, 0, 0}, {1, 1, 1}};
  mesh.colors = colors;
  const std::vector<MeshEdge> curves = {{.firstPoint = 0, .points = 2, .length = 1.7F, .diameter = 4}};
  mesh.edges = edges;
  mesh.curves = curves;
  mesh.parts = 3;
  REQUIRE(MeshFile::write(path, mesh));

  const Result<Mesh> back = MeshFile::open(path);
  REQUIRE(back);
  checkBox(back);
  CHECK(std::ranges::equal(back->vertices, mesh.vertices));
  CHECK(std::ranges::equal(back->colors, colors));
  CHECK(std::ranges::equal(back->edges, edges));
  REQUIRE(back->curves.size() == 1);
  CHECK(back->curves[0].length == 1.7F);
  CHECK(back->curves[0].diameter == 4);
  CHECK(back->parts == 3);

  SECTION("but not after something was cut off or changed") {
    QFile file(path);
    REQUIRE(file.open(QIODevice::ReadWrite));
    const QByteArray data = file.readAll();
    for (const qsizetype size : {qsizetype{0}, qsizetype{50}, qsizetype{96}, data.size() - 40}) {
      REQUIRE(file.resize(size));
      CHECK_FALSE(MeshFile::open(path));
      file.seek(0);
      file.write(data);
      file.flush();
    }
    // A number of vertices that cannot be.
    file.seek(8);
    file.write(QByteArray(8, '\x7f'));
    file.flush();
    CHECK_FALSE(MeshFile::open(path));
  }
}
