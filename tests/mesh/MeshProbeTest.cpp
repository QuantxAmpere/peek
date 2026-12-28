#include <catch2/catch_test_macros.hpp>
#include <vector>

#include "mesh/MeshProbe.hpp"

using namespace peek;

namespace {

// A triangle at that height, as a face with that diameter.
void add(std::vector<MeshVertex>& vertices, std::vector<MeshFace>& faces, float z, float diameter) {
  MeshFace face{.firstVertex = static_cast<std::uint32_t>(vertices.size()), .vertices = 3, .diameter = diameter, .bounds = {}};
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

TEST_CASE("The closest edge that can be seen is found") {
  std::vector<MeshVertex> vertices;
  std::vector<MeshFace> faces;
  add(vertices, faces, 5, 0);
  const std::vector<QVector3D> points = {{0, 0, 5}, {10, 0, 5}, {0, 0, 5}, {0, 10, 5}, {2, -5, 0}, {2, 5, 0}};
  const std::vector<MeshEdge> curves = {{.firstPoint = 0, .points = 2, .length = 1}, {.firstPoint = 2, .points = 2, .length = 2}, {.firstPoint = 4, .points = 2, .length = 3}};
  Mesh mesh;
  mesh.vertices = vertices;
  mesh.faces = faces;
  mesh.edges = points;
  mesh.curves = curves;
  mesh.bounds.add({0, -5, 0});
  mesh.bounds.add({10, 10, 5});

  const auto length = [&mesh](QVector3D eye, QVector3D direction, float reach) {
    const auto edge = edgeAt(mesh, eye, direction, reach);
    return edge ? edge->length : 0;
  };
  CHECK(length({5, 0.1F, 25}, {0, 0, -1}, 0.01F) == 1);
  CHECK(length({0.1F, 5, 25}, {0, 0, -1}, 0.01F) == 2);
  CHECK(length({5, 0.3F, 25}, {0, 0, -1}, 0.01F) == 0);  // too far beside it
  CHECK(length({5, 0.3F, 65}, {0, 0, -1}, 0.01F) == 1);  // but not from further away
  CHECK(length({5, 0.1F, 25}, {0, 0, -2}, 0.02F) == 1);
  CHECK(length({5, 0.1F, 25}, {0, 0, 1}, 0.01F) == 0);  // behind the eye
  CHECK(length({12, 0, 25}, {0, 0, -1}, 0.01F) == 0);   // beyond its end
  CHECK(length({2, 2, 25}, {0, 0, -1}, 0.01F) == 0);    // behind the face
  CHECK(length({2, -3, 25}, {0, 0, -1}, 0.01F) == 3);   // beside the face
  CHECK(length({2, 2, -25}, {0, 0, 1}, 0.01F) == 3);    // from below
}
