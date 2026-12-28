#include "worker/MeshBuilder.hpp"

#include <algorithm>
#include <cmath>

namespace peek {

void MeshBuilder::add(const std::array<Corner, 3>& corners) {
  const auto isFinite = [](const Corner& corner) { return std::isfinite(corner.position.x()) && std::isfinite(corner.position.y()) && std::isfinite(corner.position.z()); };
  if (!std::ranges::all_of(corners, isFinite)) return;
  const QVector3D& a = corners[0].position;
  const QVector3D& b = corners[1].position;
  const QVector3D& c = corners[2].position;
  measure_.add(a, b, c);
  if (!memory_.faces.empty()) {
    MeshFace& face = memory_.faces.back();
    face.vertices += 3;
    for (const Corner& corner : corners)
      face.bounds.add(corner.position);
  }
  const QVector3D flat = QVector3D::crossProduct(b - a, c - a);
  for (const Corner& corner : corners) {
    const QVector3D& at = corner.position;
    memory_.vertices.push_back({.x = at.x(), .y = at.y(), .z = at.z(), .normal = packNormal(corner.normal.isNull() ? flat : corner.normal)});
    memory_.colors.push_back(corner.color);
    hasColors_ = hasColors_ || qAlpha(corner.color) != 0;
  }
}

void MeshBuilder::beginFace(float diameter) {
  memory_.faces.push_back({.firstVertex = static_cast<std::uint32_t>(memory_.vertices.size()), .vertices = 0, .diameter = diameter, .bounds = {}});
}

void MeshBuilder::addEdge(std::span<const QVector3D> corners, float length, float diameter) {
  if (corners.size() < 2) return;
  memory_.curves.push_back({.firstPoint = static_cast<std::uint32_t>(memory_.edges.size()), .points = static_cast<std::uint32_t>((corners.size() - 1) * 2), .length = length, .diameter = diameter});
  for (std::size_t i = 1; i < corners.size(); ++i) {
    memory_.edges.push_back(corners[i - 1]);
    memory_.edges.push_back(corners[i]);
    edges_.add(corners[i - 1]);
    edges_.add(corners[i]);
  }
}

std::optional<Mesh> MeshBuilder::finish(std::int64_t parts) {
  if (memory_.vertices.empty() && memory_.edges.empty()) return std::nullopt;
  if (!hasColors_) memory_.colors = {};
  const auto memory = std::make_shared<Memory>(std::move(memory_));
  Mesh mesh;
  mesh.vertices = memory->vertices;
  mesh.colors = memory->colors;
  mesh.edges = memory->edges;
  mesh.curves = memory->curves;
  mesh.faces = memory->faces;
  mesh.memory = memory;
  mesh.parts = parts;
  measure_.writeTo(mesh);
  mesh.bounds.add(edges_);
  return mesh;
}

}  // namespace peek
