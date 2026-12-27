#pragma once

#include <QVector3D>
#include <algorithm>
#include <limits>

namespace peek {

// The smallest box around some points.
struct Bounds {
  QVector3D low{kFar, kFar, kFar};
  QVector3D high{-kFar, -kFar, -kFar};

  bool isEmpty() const { return low.x() > high.x(); }

  QVector3D size() const { return isEmpty() ? QVector3D() : high - low; }

  QVector3D center() const { return isEmpty() ? QVector3D() : (low + high) / 2; }

  // Of the ball around the box.
  float radius() const { return size().length() / 2; }

  void add(QVector3D point) {
    for (int axis = 0; axis < 3; ++axis) {
      low[axis] = std::min(low[axis], point[axis]);
      high[axis] = std::max(high[axis], point[axis]);
    }
  }

  void add(const Bounds& other) {
    if (other.isEmpty()) return;
    add(other.low);
    add(other.high);
  }

  bool operator==(const Bounds&) const = default;

 private:
  static constexpr float kFar = std::numeric_limits<float>::max();
};

}  // namespace peek
