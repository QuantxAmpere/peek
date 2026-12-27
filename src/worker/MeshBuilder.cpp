#include "worker/MeshBuilder.hpp"

#include <algorithm>
#include <cmath>

namespace peek {

void MeshBuilder::add(const std::array<Corner, 3>& corners) {
  const auto isFinite = [](const Corner& corner) {
    return std::isfinite(corner.position.x()) && std::isfinite(corner.position.y()) &&
           std::isfinite(corner.position.z());
  };
  if (!std::ranges::all_of(corners, isFinite)) return;
  const QVector3D& a = corners[0].position;
  const QVector3D& b = corners[1].position;
  const QVector3D& c = corners[2].position;
  measure_.add(a, b, c);
  const QVector3D flat = QVector3D::crossProduct(b - a, c - a);
  for (const Corner& corner : corners) {
    const QVector3D& at = corner.position;
    memory_.vertices.push_back({.x = at.x(),
                                .y = at.y(),
                                .z = at.z(),
                                .normal = packNormal(corner.normal.isNull() ? flat : corner.normal)});
    memory_.colors.push_back(corner.color);
    hasColors_ = hasColors_ || qAlpha(corner.color) != 0;
  }
}

std::optional<Mesh> MeshBuilder::finish(std::int64_t parts) {
  if (memory_.vertices.empty()) return std::nullopt;
  if (!hasColors_) memory_.colors = {};
  const auto memory = std::make_shared<Memory>(std::move(memory_));
  Mesh mesh;
  mesh.vertices = memory->vertices;
  mesh.colors = memory->colors;
  mesh.memory = memory;
  mesh.parts = parts;
  measure_.writeTo(mesh);
  return mesh;
}

}  // namespace peek
