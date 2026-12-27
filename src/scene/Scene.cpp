#include "scene/Scene.hpp"

#include <QFile>
#include <algorithm>
#include <cmath>
#include <utility>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

float brightness(const QColor& color) {
  return (0.2126F * color.redF()) + (0.7152F * color.greenF()) + (0.0722F * color.blueF());
}

}  // namespace

float gridStep(const Bounds& bounds) {
  const float radius = std::max(1e-6F, bounds.radius());
  return std::pow(10.0F, std::floor(std::log10(radius / 2.5F)));
}

SceneUniforms SceneState::uniforms(const QMatrix4x4& correction) const {
  SceneUniforms uniforms;
  const QMatrix4x4 whole = correction * matrix;
  std::copy_n(whole.constData(), 16, uniforms.matrix.begin());
  uniforms.eye = SceneUniforms::vector(eye);
  const QVector3D ahead = QVector3D::crossProduct(right, up);  // toward the eye
  uniforms.key = SceneUniforms::vector((ahead + right * -0.55F + up * 0.75F).normalized());
  // Between these two colors of the theme lies every shade of the model.
  const bool isLight = brightness(background) > brightness(text);
  uniforms.dark = SceneUniforms::color(isLight ? text : background);
  uniforms.light = SceneUniforms::color(isLight ? background : text);
  uniforms.accent = SceneUniforms::color(accent);
  uniforms.line = SceneUniforms::color(line);
  uniforms.center = SceneUniforms::vector(bounds.center(), std::max(1e-6F, bounds.radius()));
  uniforms.ground = {bounds.isEmpty() ? 0 : bounds.low.z(), gridStep(bounds), sweep, groundOpacity};
  return uniforms;
}

QShader readShader(const QString& name) {
  QFile file(u":/peek/scene/shaders/%1.qsb"_s.arg(name));
  return file.open(QIODevice::ReadOnly) ? QShader::fromSerialized(file.readAll()) : QShader();
}

}  // namespace peek
