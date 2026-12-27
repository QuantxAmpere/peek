#include "mesh/MeshProbe.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace peek {
namespace {

// Whether the ray gets into the box before `nearest`.
bool hits(const Bounds& bounds, QVector3D eye, QVector3D direction, float nearest) {
  float from = 0;
  float to = nearest;
  for (int axis = 0; axis < 3; ++axis) {
    const float inverse = 1 / direction[axis];  // may be infinite, which works out
    float one = (bounds.low[axis] - eye[axis]) * inverse;
    float other = (bounds.high[axis] - eye[axis]) * inverse;
    if (std::isnan(one) || std::isnan(other)) continue;  // right along one of its sides
    if (one > other) std::swap(one, other);
    from = std::max(from, one);
    to = std::min(to, other);
  }
  return from <= to;
}

// How far away the triangle is, in lengths of `direction`. Infinite if the ray misses it.
float distanceTo(const MeshVertex* corners, QVector3D eye, QVector3D direction) {
  constexpr float kNever = std::numeric_limits<float>::infinity();
  const QVector3D a = corners[0].position();
  const QVector3D u = corners[1].position() - a;
  const QVector3D v = corners[2].position() - a;
  const QVector3D p = QVector3D::crossProduct(direction, v);
  const float volume = QVector3D::dotProduct(u, p);
  if (volume == 0) return kNever;
  const QVector3D t = eye - a;
  const float first = QVector3D::dotProduct(t, p) / volume;
  if (first < 0 || first > 1) return kNever;
  const QVector3D q = QVector3D::crossProduct(t, u);
  const float second = QVector3D::dotProduct(direction, q) / volume;
  if (second < 0 || first + second > 1) return kNever;
  const float distance = QVector3D::dotProduct(v, q) / volume;
  return distance > 0 ? distance : kNever;
}

}  // namespace

std::optional<MeshFace> faceAt(const Mesh& mesh, QVector3D eye, QVector3D direction) {
  float nearest = std::numeric_limits<float>::infinity();
  std::optional<MeshFace> found;
  for (const MeshFace& face : mesh.faces) {
    if (!hits(face.bounds, eye, direction, nearest)) continue;
    const auto vertices = mesh.vertices.subspan(face.firstVertex, face.vertices);
    for (std::size_t i = 0; i < vertices.size(); i += 3) {
      const float distance = distanceTo(&vertices[i], eye, direction);
      if (distance >= nearest) continue;
      nearest = distance;
      found = face;
    }
  }
  return found;
}

}  // namespace peek
