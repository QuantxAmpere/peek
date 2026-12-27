#pragma once

#include <rhi/qrhi.h>
#include <QColor>
#include <QMatrix4x4>
#include <QVector3D>
#include <array>

#include "mesh/Bounds.hpp"

namespace peek {

// The block that all shaders of a 3D view share.
struct SceneUniforms {
  using Vector = std::array<float, 4>;

  std::array<float, 16> matrix{};
  Vector eye{};
  Vector key{};
  Vector dark{};
  Vector light{};
  Vector accent{};
  Vector line{};
  Vector center{};
  Vector ground{};
  Vector look{};
  Vector bed{};
  Vector drawn{};

  static Vector vector(QVector3D value, float last = 0) { return {value.x(), value.y(), value.z(), last}; }

  static Vector color(const QColor& value) { return {value.redF(), value.greenF(), value.blueF(), 1}; }
};

static_assert(sizeof(SceneUniforms) == 240);

// Everything about the view that is the same for all kinds of models.
struct SceneState {
  QMatrix4x4 matrix;
  QVector3D eye;
  QVector3D right;
  QVector3D up;
  Bounds bounds;
  QColor background;
  QColor text;
  QColor accent;
  QColor line;
  float groundOpacity = 1;
  std::array<float, 4> bed{};  // of a printer: left, front, right, back; all 0 without one
  float bedDrawn = 1;
  float sweep = -1;  // 0 to 1 while something is being read

  // Without `look`, which is up to the model.
  SceneUniforms uniforms(const QMatrix4x4& correction) const;
};

// The distance between two lines of the ground, in millimeters: 1, 10, 100, …
float gridStep(const Bounds& bounds);

QShader readShader(const QString& path);

}  // namespace peek
