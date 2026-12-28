#pragma once

#include <QColor>
#include <QVector3D>
#include <array>
#include <optional>
#include <span>
#include <vector>

#include "mesh/MeshMeasure.hpp"

namespace peek {

// Collects the triangles of a mesh whose number is not known before.
class MeshBuilder {
 public:
  struct Corner {
    QVector3D position;
    QVector3D normal;  // null: that of the triangle
    QRgb color = 0;    // without alpha: none
  };

  void add(const std::array<Corner, 3>& corners);
  // The triangles that follow belong to a face of a CAD model. `diameter` as in MeshFace.
  void beginFace(float diameter);
  // Lines from corner to corner. Without triangles they are a mesh as well. The rest as in MeshEdge.
  void addEdge(std::span<const QVector3D> corners, float length, float diameter);

  std::size_t vertices() const { return memory_.vertices.size(); }

  // Empty if there was nothing. Uses up the builder.
  std::optional<Mesh> finish(std::int64_t parts);

 private:
  struct Memory {
    std::vector<MeshVertex> vertices;
    std::vector<QRgb> colors;
    std::vector<QVector3D> edges;
    std::vector<MeshEdge> curves;
    std::vector<MeshFace> faces;
  };

  Memory memory_;
  Bounds edges_;
  MeshMeasure measure_;
  bool hasColors_ = false;
};

}  // namespace peek
