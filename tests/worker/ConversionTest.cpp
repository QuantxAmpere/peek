#include <archive.h>
#include <archive_entry.h>
#include <QFile>
#include <QTemporaryDir>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <vector>

#include "worker/AssimpReader.hpp"
#include "worker/ThreeMfReader.hpp"

using namespace peek;
using Catch::Approx;
using Qt::StringLiterals::operator""_s;

namespace {

constexpr auto kPoints = R"(<vertices><vertex x="0" y="0" z="0"/><vertex x="10" y='0' z="0"/>)"
                         R"(<vertex x="0" y="10" z="0"/><vertex x="0" y="0" z="10"/></vertices>)";
constexpr auto kTriangles = R"(<triangles><triangle v1="0" v2="2" v3="1"/><triangle v1="0" v2="1" v3="3"/>)"
                            R"(<triangle v1="1" v2="2" v3="3"/><triangle v1="0" v2="3" v3="2"/></triangles>)";

struct Entry {
  const char* name;
  QByteArray content;
};

QByteArray model(const QByteArray& resources, const QByteArray& items,
                 const QByteArray& unit = "millimeter") {
  return R"(<?xml version="1.0"?><!-- a > here --><model unit=")" + unit + R"("><resources>)" + resources +
         "</resources><build>" + items + "</build></model>";
}

QByteArray object(int id, const QByteArray& attributes = {}) {
  return R"(<object id=")" + QByteArray::number(id) + R"(" )" + attributes + "><mesh>" + kPoints +
         kTriangles + "</mesh></object>";
}

Result<Mesh> read3mf(const std::vector<Entry>& entries) {
  const QTemporaryDir folder;
  const QByteArray path = QFile::encodeName(folder.filePath(u"test.3mf"_s));
  archive* writer = archive_write_new();
  archive_write_set_format_zip(writer);
  REQUIRE(archive_write_open_filename(writer, path.constData()) == ARCHIVE_OK);
  for (const Entry& each : entries) {
    archive_entry* entry = archive_entry_new();
    archive_entry_set_pathname(entry, each.name);
    archive_entry_set_size(entry, each.content.size());
    archive_entry_set_filetype(entry, AE_IFREG);
    archive_entry_set_perm(entry, 0644);
    archive_write_header(writer, entry);
    archive_write_data(writer, each.content.constData(), static_cast<std::size_t>(each.content.size()));
    archive_entry_free(entry);
  }
  archive_write_free(writer);
  return ThreeMfReader::read(path);
}

Result<Mesh> readOther(const QString& name, const QByteArray& content) {
  const QTemporaryDir folder;
  QFile file(folder.filePath(name));
  REQUIRE(file.open(QIODevice::WriteOnly));
  file.write(content);
  file.close();
  return readWithAssimp(QFile::encodeName(file.fileName()));
}

}  // namespace

TEST_CASE("3MF: units and places on the bed") {
  const auto mesh = read3mf(
      {{"3D/3dmodel.model",
        model(object(1), R"(<item objectid="1" transform="1 0 0 0 1 0 0 0 1 5 0 0"/>)", "centimeter")}});
  REQUIRE(mesh);
  CHECK(mesh->triangles() == 4);
  CHECK(mesh->bounds.low == QVector3D(50, 0, 0));
  CHECK(mesh->bounds.high == QVector3D(150, 100, 100));
  CHECK(mesh->isClosed);
  CHECK(mesh->volume == Approx(1e6 / 6));
  CHECK(mesh->colors.empty());
}

TEST_CASE("3MF: parts in files of their own, with the colors of the filaments") {
  const auto mesh = read3mf({
      {"_rels/.rels", R"(<Relationships><Relationship Target="/3D/main.model" )"
                      R"(Type="http://x/2013/01/3dmodel"/></Relationships>)"},
      {"3D/main.model",
       model(R"(<object id="9"><components><component p:path="/3D/Objects/a.model" objectid="1"/>)"
             R"(<component p:path="/3D/Objects/a.model" objectid="2" transform="1 0 0 0 1 0 0 0 1 0 0 50"/>)"
             R"(<component p:path="/3D/Objects/a.model" objectid="3"/></components></object>)",
             R"(<item objectid="9"/>)")},
      {"3D/Objects/a.model", model(object(1) + object(2) + object(3), {})},
      {"Metadata/project_settings.config", R"({"filament_colour": ["#FF0000", "#00FF00"]})"},
      {"Metadata/model_settings.config",
       R"(<config><object id="9"><metadata key="extruder" value="1"/><part id="2" subtype="normal_part"><metadata key="extruder" value="2"/></part><part id="3" subtype="modifier_part"/></object></config>)"},
  });
  REQUIRE(mesh);
  CHECK(mesh->parts == 2);
  CHECK(mesh->triangles() == 8);
  CHECK(mesh->bounds.high == QVector3D(10, 10, 60));
  REQUIRE(mesh->colors.size() == 24);
  CHECK(mesh->colors.front() == qRgb(255, 0, 0));
  CHECK(mesh->colors.back() == qRgb(0, 255, 0));
}

TEST_CASE("3MF: colors of materials and triangles") {
  QByteArray colored = object(1, R"(pid="5" pindex="1")");
  colored.replace(R"(v3="1"/>)", R"(v3="1" pid="5" p1="0"/>)");
  const auto mesh =
      read3mf({{"3D/3dmodel.model", model(R"(<basematerials id="5"><base name="a" displaycolor="#102030FF"/>)"
                                          R"(<base name="b" displaycolor="#405060"/></basematerials>)" +
                                              colored,
                                          R"(<item objectid="1"/>)")}});
  REQUIRE(mesh);
  CHECK(mesh->colors.front() == qRgb(0x10, 0x20, 0x30));
  CHECK(mesh->colors.back() == qRgb(0x40, 0x50, 0x60));
}

TEST_CASE("3MF: nonsense does no harm") {
  CHECK_FALSE(read3mf({}));
  CHECK_FALSE(read3mf({{"3D/3dmodel.model", "<model"}}));
  CHECK_FALSE(read3mf({{"3D/3dmodel.model", model(object(1), R"(<item objectid="7"/>)")}}));
  // An object that contains itself.
  CHECK_FALSE(read3mf({{"3D/3dmodel.model",
                        model(R"(<object id="1"><components><component objectid="1"/></components></object>)",
                              R"(<item objectid="1"/>)")}}));
  QByteArray wrong = model(object(1), R"(<item objectid="1"/>)");
  wrong.replace(R"(v3="3")", R"(v3="99")");
  const auto mesh = read3mf({{"3D/3dmodel.model", wrong}});
  REQUIRE(mesh);
  CHECK(mesh->triangles() == 2);
}

TEST_CASE("Other formats: OBJ as it is, glTF from meters with Y up") {
  const auto obj = readOther(u"test.obj"_s, "v 0 0 0\nv 10 0 0\nv 10 20 0\nv 0 20 0\nf 1 2 3 4\n");
  REQUIRE(obj);
  CHECK(obj->triangles() == 2);
  CHECK(obj->bounds.high == QVector3D(10, 20, 0));
  CHECK_FALSE(obj->isClosed);
  CHECK(obj->colors.empty());

  // One triangle: (0,0,0) (1,0,0) (0,2,0), in meters.
  QByteArray numbers;
  for (const float value : {0.F, 0.F, 0.F, 1.F, 0.F, 0.F, 0.F, 2.F, 0.F})
    numbers.append(reinterpret_cast<const char*>(&value), sizeof(value));
  const auto gltf = readOther(
      u"test.gltf"_s, R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0}],
    "meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,2,0]}],
    "bufferViews":[{"buffer":0,"byteLength":36}],"buffers":[{"byteLength":36,"uri":"data:application/octet-stream;base64,)" +
                          numbers.toBase64() + R"("}]})");
  REQUIRE(gltf);
  CHECK(gltf->bounds.size().x() == Approx(1000));
  CHECK(gltf->bounds.size().z() == Approx(2000));

  CHECK_FALSE(readOther(u"broken.ply"_s, "ply\nformat binary_little_endian 1.0\nelement vertex 99999999\n"));
}
