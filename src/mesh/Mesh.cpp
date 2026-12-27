#include "mesh/Mesh.hpp"

#include <cmath>

namespace peek {
namespace {

constexpr float kMost = 32767;

float sign(float value) {
  return value < 0 ? -1.0F : 1.0F;
}

std::uint32_t pack(float value) {
  return static_cast<std::uint32_t>(std::lround(std::clamp(value, -1.0F, 1.0F) * kMost) + 32768);
}

float unpack(std::uint32_t value) {
  return (static_cast<float>(value) - 32768) / kMost;
}

}  // namespace

std::uint32_t packNormal(QVector3D direction) {
  const float sum = std::abs(direction.x()) + std::abs(direction.y()) + std::abs(direction.z());
  if (!(sum > 0) || !std::isfinite(sum)) return packNormal({0, 0, 1});
  float x = direction.x() / sum;
  float y = direction.y() / sum;
  if (direction.z() < 0) {
    const float folded = (1 - std::abs(y)) * sign(x);
    y = (1 - std::abs(x)) * sign(y);
    x = folded;
  }
  return pack(x) | (pack(y) << 16U);
}

QVector3D unpackNormal(std::uint32_t packed) {
  float x = unpack(packed & 0xffffU);
  float y = unpack(packed >> 16U);
  const float z = 1 - std::abs(x) - std::abs(y);
  if (z < 0) {
    const float folded = (1 - std::abs(y)) * sign(x);
    y = (1 - std::abs(x)) * sign(y);
    x = folded;
  }
  return QVector3D(x, y, z).normalized();
}

}  // namespace peek
