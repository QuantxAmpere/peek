#include "mesh/MeshProbe.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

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

// What comes first on the way.
struct Hit {
  const MeshFace* face = nullptr;
  float distance = std::numeric_limits<float>::infinity();
};

Hit firstHit(const Mesh& mesh, QVector3D eye, QVector3D direction) {
  Hit hit;
  for (const MeshFace& face : mesh.faces) {
    if (!hits(face.bounds, eye, direction, hit.distance)) continue;
    const auto vertices = mesh.vertices.subspan(face.firstVertex, face.vertices);
    for (std::size_t i = 0; i < vertices.size(); i += 3) {
      const float distance = distanceTo(&vertices[i], eye, direction);
      if (distance < hit.distance) hit = {.face = &face, .distance = distance};
    }
  }
  return hit;
}

// Where an edge passes the line of sight.
struct Passing {
  float beside = std::numeric_limits<float>::infinity();  // for every length of the direction, like `reach`
  QVector3D place;
  const MeshEdge* edge = nullptr;
};

Passing passing(QVector3D a, QVector3D b, QVector3D eye, QVector3D direction) {
  const QVector3D along = b - a;
  const QVector3D toEye = a - eye;
  const float directions = QVector3D::dotProduct(direction, direction);
  const float mixed = QVector3D::dotProduct(direction, along);
  const float lengths = QVector3D::dotProduct(along, along);
  const float spread = (directions * lengths) - (mixed * mixed);  // 0 if they are parallel
  float part = 0;
  if (spread > 0) part = std::clamp(((mixed * QVector3D::dotProduct(direction, toEye)) - (directions * QVector3D::dotProduct(along, toEye))) / spread, 0.0F, 1.0F);
  const QVector3D place = a + (along * part);
  const float distance = QVector3D::dotProduct(place - eye, direction) / directions;
  if (!(distance > 0)) return {};
  return {.beside = (place - eye - (direction * distance)).length() / distance, .place = place};
}

// Edges lie on the curved surfaces, but the triangles run a little beside them.
constexpr float kInFront = 0.003F;  // of the size of everything

}  // namespace

std::optional<MeshFace> faceAt(const Mesh& mesh, QVector3D eye, QVector3D direction) {
  const Hit hit = firstHit(mesh, eye, direction);
  return hit.face == nullptr ? std::nullopt : std::optional(*hit.face);
}

std::optional<MeshEdge> edgeAt(const Mesh& mesh, QVector3D eye, QVector3D direction, float reach) {
  std::vector<Passing> near;
  for (const MeshEdge& edge : mesh.curves) {
    Passing closest;
    const auto points = mesh.edges.subspan(edge.firstPoint, edge.points);
    for (std::size_t i = 0; i + 1 < points.size(); i += 2) {
      const Passing here = passing(points[i], points[i + 1], eye, direction);
      if (here.beside < closest.beside) closest = here;
    }
    if (closest.beside > reach) continue;
    closest.edge = &edge;
    near.push_back(closest);
  }
  std::ranges::sort(near, {}, &Passing::beside);
  const float tolerance = mesh.bounds.size().length() * kInFront;
  for (const Passing& each : near) {
    const QVector3D way = each.place - eye;
    // In lengths of `way`, so the edge itself is at 1.
    if (firstHit(mesh, eye, way).distance >= 1 - (tolerance / way.length())) return *each.edge;
  }
  return std::nullopt;
}

}  // namespace peek
