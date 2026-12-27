#include "viewers/gcode/GcodeSketch.hpp"

#include <algorithm>
#include <cmath>
#include <thread>

#include "core/Parallel.hpp"

namespace peek {
namespace {

QVector3D vector(const std::array<float, 3>& point) {
  return {point[0], point[1], point[2]};
}

// How far the point is from the line between the two others.
float distance(QVector3D point, QVector3D from, QVector3D to) {
  const QVector3D along = to - from;
  const float length = along.lengthSquared();
  if (length <= 0) return (point - from).length();
  const float part = std::clamp(QVector3D::dotProduct(point - from, along) / length, 0.0F, 1.0F);
  return (point - (from + along * part)).length();
}

}  // namespace

GcodeChunk simplify(const GcodeChunk& chunk, float tolerance) {
  // The last points that were left out: all of them have to stay close. Not all points of a long curve have
  // to be checked, because it leaves the tolerance quickly.
  constexpr std::size_t kMostJoined = 24;
  GcodeChunk result;
  result.lines.reserve(chunk.lines.size() / 2);
  result.facts.reserve(chunk.lines.size() / 2);
  result.bounds = chunk.bounds;
  std::size_t first = 0;
  while (first < chunk.lines.size()) {
    GcodeLine joined = chunk.lines[first];
    const GcodeLineFacts& facts = chunk.facts[first];
    std::size_t next = first + 1;
    for (; next < chunk.lines.size() && next - first < kMostJoined; ++next) {
      const GcodeLine& candidate = chunk.lines[next];
      const GcodeLineFacts& other = chunk.facts[next];
      if (candidate.from != joined.to || other.type != facts.type || other.tool != facts.tool ||
          other.layer != facts.layer)
        break;
      bool isClose = true;
      for (std::size_t i = first; i < next && isClose; ++i)
        isClose = distance(vector(chunk.lines[i].to), vector(joined.from), vector(candidate.to)) <= tolerance;
      if (!isClose) break;
      joined.to = candidate.to;
      joined.duration = candidate.end() - joined.start;
    }
    result.lines.push_back(joined);
    result.facts.push_back(facts);
    first = next;
  }
  return result;
}

void addSketch(GcodeModel& model, const std::stop_token& stop) {
  const int threads = std::max(1, static_cast<int>(std::thread::hardware_concurrency()) / 2);
  GcodeChunks sketch = model.chunks;
  float error = 0;
  for (float tolerance = 0.02F; tolerance < 2 && !stop.stop_requested(); tolerance *= 2) {
    GcodeChunks next(sketch.size());
    inParallel(static_cast<int>(sketch.size()), threads, [&](int index) {
      const auto at = static_cast<std::size_t>(index);
      if (!stop.stop_requested())
        next[at] = std::make_shared<const GcodeChunk>(simplify(*sketch[at], tolerance));
    });
    if (stop.stop_requested()) return;
    sketch = std::move(next);
    error += tolerance;
    std::int64_t lines = 0;
    for (const auto& chunk : sketch)
      lines += std::ssize(chunk->lines);
    if (lines <= kManyLines) break;
  }
  model.sketch = std::move(sketch);
  model.sketchError = error;
}

}  // namespace peek
