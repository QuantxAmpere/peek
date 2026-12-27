#pragma once

#include <QByteArrayView>
#include <functional>
#include <optional>
#include <stop_token>
#include <vector>

#include "scene/Cloud.hpp"

namespace peek {

// The points in a STEP file, found without understanding anything else of it. They are there long before the
// surfaces are.
class StepPoints {
 public:
  static constexpr std::size_t kMost = 200'000;

  // Calls `publish` with more of them whenever there are enough to see a difference. In millimeters.
  static void scan(const QByteArray& path, const std::stop_token& stop,
                   const std::function<void(Cloud)>& publish);

  // Around the points without the few that are the farthest out in each direction.
  static Bounds boundsOf(const std::vector<CloudPoint>& points);

  // "'',(1.,2.5E1,-3.)" after CARTESIAN_POINT and its bracket. Nothing if it is in a plane, or no point at
  // all.
  static std::optional<QVector3D> parse(QByteArrayView arguments);

  // Millimeters per unit, if this part of the file says so.
  static std::optional<float> unitIn(QByteArrayView text);
};

}  // namespace peek
