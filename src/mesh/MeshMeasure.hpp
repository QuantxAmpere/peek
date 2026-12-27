#pragma once

#include <QVector3D>
#include <cstdint>

#include "mesh/Mesh.hpp"

namespace peek {

// Adds up what is known about a mesh, triangle by triangle. Parts of it can be measured on different threads.
class MeshMeasure {
 public:
  void add(QVector3D a, QVector3D b, QVector3D c);
  void add(const MeshMeasure& other);

  void writeTo(Mesh& mesh) const;

 private:
  Bounds bounds_;
  double twiceSurface_ = 0;
  double sixVolumes_ = 0;
  // Every edge has a number that depends on its two ends. In a closed mesh each occurs an even number of
  // times, so that nothing is left when all of them are combined with XOR. This needs no table of all edges.
  std::uint64_t openEdges_ = 0;
};

}  // namespace peek
