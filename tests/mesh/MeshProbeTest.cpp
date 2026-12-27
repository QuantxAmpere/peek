#include <catch2/catch_test_macros.hpp>
#include <vector>

#include "mesh/MeshProbe.hpp"

using namespace peek;

namespace {

// A triangle at that height, as a face with that diameter.
void add(std::vector<MeshVertex>& vertices, std::vector<MeshFace>& faces, float z, float diameter) {
  MeshFace face{.firstVertex = static_cast<std::uint32_t>(vertices.size()),
                .vertices = 3,
                .diameter = diameter,
                .bounds = {}};
  for (const QVector3D corner : {QVector3D(0, 0, z), QVector3D(10, 0, z), QVector3D(0, 10, z)}) {
    MeshVertex vertex{};
    vertex.x = corner.x();
    vertex.y = corner.y();
    vertex.z = corner.z();
    vertices.push_back(vertex);
    face.bounds.add(corner);
  }
  faces.push_back(face);
}

}  // namespace

TEST_CASE("The nearest face on the way is found") {
  std::vector<MeshVertex> vertices;
  std::vector<MeshFace> faces;
  add(vertices, faces, 0, 1);
  add(vertices, faces, 5, 2);
  Mesh mesh;
  mesh.vertices = vertices;
  mesh.faces = faces;

  const auto diameter = [&mesh](QVector3D eye, QVector3D direction) {
    const auto face = faceAt(mesh, eye, direction);
    return face ? face->diameter : 0;
  };
  CHECK(diameter({2, 2, 20}, {0, 0, -1}) == 2);
  CHECK(diameter({2, 2, -20}, {0, 0, 3}) == 1);
  CHECK(diameter({2, 2, 3}, {0, 0, -0.1F}) == 1);
  CHECK(diameter({2, 2, 20}, {0, 0, 1}) == 0);   // behind the eye
  CHECK(diameter({9, 9, 20}, {0, 0, -1}) == 0);  // in the box, but beside the triangle
  CHECK(diameter({-10, 2, 5}, {1, 0, 0}) == 0);  // along the face
  CHECK(diameter({-8, 2, 15}, {1, 0, -1}) == 2);
}
