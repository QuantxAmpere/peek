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

// A face of a CAD model: a run of triangles that lie on one surface.
struct MeshFace {
  std::uint32_t firstVertex = 0;
  std::uint32_t vertices = 0;
  float diameter = 0;  // of a cylinder; 0 for everything else
  Bounds bounds;
};

static_assert(sizeof(MeshFace) == 36);

// An edge of a CAD model: a run of lines. What it measures comes from the curve, not from the lines.
struct MeshEdge {
  std::uint32_t firstPoint = 0;
  std::uint32_t points = 0;
  float length = 0;
  float diameter = 0;  // of a circle or a part of one; 0 for everything else
};

static_assert(sizeof(MeshEdge) == 16);

// Triangles in millimeters, Z is up. It does not change any more once somebody else has it.
struct Mesh {
  std::shared_ptr<const void> memory;    // what the spans point to
  std::span<const MeshVertex> vertices;  // three for every triangle
  std::span<const QRgb> colors;          // one for every vertex, or none at all
  std::span<const QVector3D> edges;      // pairs, of CAD models
  std::span<const MeshEdge> curves;      // which of them belong together
  std::span<const MeshFace> faces;       // of CAD models

  Bounds bounds;
  double surface = 0;     // mm²
  double volume = 0;      // mm³, only right if it is closed
  bool isClosed = false;  // every edge belongs to two triangles
  std::int64_t parts = 1;

  std::int64_t triangles() const { return static_cast<std::int64_t>(vertices.size() / 3); }

  std::int64_t memoryCost() const { return static_cast<std::int64_t>(vertices.size_bytes() + colors.size_bytes() + edges.size_bytes() + curves.size_bytes() + faces.size_bytes()); }
};

}  // namespace peek
