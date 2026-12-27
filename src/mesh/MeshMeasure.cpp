#include "mesh/MeshMeasure.hpp"

#include <array>
#include <bit>
#include <cmath>

namespace peek {
namespace {

using Exact = std::array<double, 3>;

Exact exact(QVector3D point) {
  return {static_cast<double>(point.x()), static_cast<double>(point.y()), static_cast<double>(point.z())};
}

Exact between(const Exact& from, const Exact& to) {
  return {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
}

// Spreads every bit of the input over all of the output.
std::uint64_t scramble(std::uint64_t value) {
  value ^= value >> 30U;
  value *= 0xbf58476d1ce4e5b9U;
  value ^= value >> 27U;
  value *= 0x94d049bb133111ebU;
  return value ^ (value >> 31U);
}

std::uint64_t numberOf(QVector3D point) {
  const auto bits = [](float value) { return std::bit_cast<std::uint32_t>(value + 0.0F); };  // -0 is 0
  const std::uint64_t xy = (std::uint64_t{bits(point.x())} << 32U) | bits(point.y());
  return scramble(scramble(xy) + bits(point.z()) + 0x9e3779b97f4a7c15U);
}

// The same in both directions.
std::uint64_t edgeBetween(std::uint64_t one, std::uint64_t other) {
  return one == other ? 0 : scramble(one + other);
}

}  // namespace

void MeshMeasure::add(QVector3D a, QVector3D b, QVector3D c) {
  bounds_.add(a);
  bounds_.add(b);
  bounds_.add(c);
  const Exact from = exact(a);
  const Exact u = between(from, exact(b));
  const Exact v = between(from, exact(c));
  const Exact cross = {(u[1] * v[2]) - (u[2] * v[1]), (u[2] * v[0]) - (u[0] * v[2]),
                       (u[0] * v[1]) - (u[1] * v[0])};
  twiceSurface_ += std::sqrt((cross[0] * cross[0]) + (cross[1] * cross[1]) + (cross[2] * cross[2]));
  sixVolumes_ += (from[0] * cross[0]) + (from[1] * cross[1]) + (from[2] * cross[2]);
  const std::uint64_t first = numberOf(a);
  const std::uint64_t second = numberOf(b);
  const std::uint64_t third = numberOf(c);
  openEdges_ ^= edgeBetween(first, second) ^ edgeBetween(second, third) ^ edgeBetween(third, first);
}

void MeshMeasure::add(const MeshMeasure& other) {
  bounds_.add(other.bounds_);
  twiceSurface_ += other.twiceSurface_;
  sixVolumes_ += other.sixVolumes_;
  openEdges_ ^= other.openEdges_;
}

void MeshMeasure::writeTo(Mesh& mesh) const {
  mesh.bounds = bounds_;
  mesh.surface = twiceSurface_ / 2;
  mesh.volume = std::abs(sixVolumes_) / 6;
  mesh.isClosed = openEdges_ == 0 && mesh.triangles() > 0;
}

}  // namespace peek
