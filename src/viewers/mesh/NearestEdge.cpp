#include "viewers/mesh/NearestEdge.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <thread>

#include "core/Parallel.hpp"
#include "mesh/Bounds.hpp"

namespace peek {
namespace {

constexpr float kMostSamples = 100'000;
constexpr std::size_t kTogether = 1024;  // points for a thread at a time
constexpr float kPart = 0.005F;          // of the size of everything lies between two samples of a long edge

}  // namespace

NearestEdge::NearestEdge(std::span<const QVector3D> edges) {
  Bounds bounds;
  float length = 0;
  for (std::size_t i = 0; i + 1 < edges.size(); i += 2) {
    bounds.add(edges[i]);
    bounds.add(edges[i + 1]);
    length += (edges[i + 1] - edges[i]).length();
  }
  const float step = std::max({1e-6F, bounds.size().length() * kPart, length / kMostSamples});
  for (std::size_t i = 0; i + 1 < edges.size(); i += 2) {
    const QVector3D along = edges[i + 1] - edges[i];
    const float parts = std::max(1.0F, std::ceil(along.length() / step));
    for (float part = 0; part < parts; ++part)
      tree_.push_back(edges[i] + along * (part / parts));
  }
  sort(0, tree_.size(), 0);
}

void NearestEdge::sort(std::size_t from, std::size_t to, int axis) {
  if (to - from < 2) return;
  const std::size_t middle = from + ((to - from) / 2);
  const auto at = [this](std::size_t index) { return tree_.begin() + static_cast<std::ptrdiff_t>(index); };
  std::nth_element(at(from), at(middle), at(to), [axis](const QVector3D& a, const QVector3D& b) { return a[axis] < b[axis]; });
  sort(from, middle, (axis + 1) % 3);
  sort(middle + 1, to, (axis + 1) % 3);
}

void NearestEdge::search(QVector3D point, std::size_t from, std::size_t to, int axis, std::size_t& best, float& bestDistance) const {
  if (from >= to) return;
  const std::size_t middle = from + ((to - from) / 2);
  const float distance = (tree_[middle] - point).lengthSquared();
  if (distance < bestDistance) {
    bestDistance = distance;
    best = middle;
  }
  const float side = point[axis] - tree_[middle][axis];
  const int next = (axis + 1) % 3;
  if (side < 0) {
    search(point, from, middle, next, best, bestDistance);
    if (side * side < bestDistance) search(point, middle + 1, to, next, best, bestDistance);
  } else {
    search(point, middle + 1, to, next, best, bestDistance);
    if (side * side < bestDistance) search(point, from, middle, next, best, bestDistance);
  }
}

QVector3D NearestEdge::to(QVector3D point) const {
  if (tree_.empty()) return point;
  std::size_t best = 0;
  float distance = std::numeric_limits<float>::max();
  search(point, 0, tree_.size(), 0, best, distance);
  return tree_[best];
}

Cloud NearestEdge::settle(const MeshSource::Clouds& clouds, std::span<const QVector3D> edges, const std::stop_token& stop) {
  const NearestEdge nearest(edges);
  Cloud settled;
  for (const auto& cloud : clouds)
    settled.points.insert(settled.points.end(), cloud->points.begin(), cloud->points.end());
  const std::size_t count = settled.points.size();
  inParallel(static_cast<int>((count + kTogether - 1) / kTogether), static_cast<int>(std::clamp(std::thread::hardware_concurrency(), 1U, 8U)), [&](int part) {
    if (stop.stop_requested()) return;
    const std::size_t from = static_cast<std::size_t>(part) * kTogether;
    for (CloudPoint& point : std::span(settled.points).subspan(from, std::min(kTogether, count - from)))
      point.to = nearest.to(point.from);
  });
  return stop.stop_requested() ? Cloud() : settled;
}

}  // namespace peek
