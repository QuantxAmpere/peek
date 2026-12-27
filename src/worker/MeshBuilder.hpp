#pragma once

#include <QColor>
#include <QVector3D>
#include <array>
#include <optional>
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

  // Empty if there were no triangles. Uses up the builder.
  std::optional<Mesh> finish(std::int64_t parts);

 private:
  struct Memory {
    std::vector<MeshVertex> vertices;
    std::vector<QRgb> colors;
  };

  Memory memory_;
  MeshMeasure measure_;
  bool hasColors_ = false;
};

}  // namespace peek
