#pragma once

#include <QVector3D>
#include <vector>

#include "mesh/Bounds.hpp"

namespace peek {

// A point of a model whose surfaces are not known yet, and where it goes once they are.
struct CloudPoint {
  QVector3D from;
  QVector3D to;
};

struct Cloud {
  std::vector<CloudPoint> points;
  Bounds bounds;  // of most of them: some help to construct something and are far away from everything
};

}  // namespace peek
