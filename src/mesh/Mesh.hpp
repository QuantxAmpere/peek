#pragma once

#include <QColor>
#include <QVector3D>
#include <cstdint>
#include <memory>
#include <span>

#include "mesh/Bounds.hpp"

namespace peek {

// A corner of a triangle, as the graphics card gets it.
struct MeshVertex {
  float x = 0;
  float y = 0;
  float z = 0;
  std::uint32_t normal = 0;  // see packNormal()

  QVector3D position() const { return {x, y, z}; }

  bool operator==(const MeshVertex&) const = default;
};

static_assert(sizeof(MeshVertex) == 16);

// A direction in 32 bits: folded onto an octahedron, whose two coordinates take 16 bits each.
std::uint32_t packNormal(QVector3D direction);
QVector3D unpackNormal(std::uint32_t packed);

// Triangles in millimeters, Z is up. It does not change any more once somebody else has it.
struct Mesh {
  std::shared_ptr<const void> memory;    // what the spans point to
  std::span<const MeshVertex> vertices;  // three for every triangle
  std::span<const QRgb> colors;          // one for every vertex, or none at all
  std::span<const QVector3D> edges;      // pairs, for STEP

  Bounds bounds;
  double surface = 0;     // mm²
  double volume = 0;      // mm³, only right if it is closed
  bool isClosed = false;  // every edge belongs to two triangles
  std::int64_t parts = 1;

  std::int64_t triangles() const { return static_cast<std::int64_t>(vertices.size() / 3); }

  std::int64_t memoryCost() const {
    return static_cast<std::int64_t>(vertices.size_bytes() + colors.size_bytes() + edges.size_bytes());
  }
};

}  // namespace peek
