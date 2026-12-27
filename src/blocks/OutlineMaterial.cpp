#include "blocks/OutlineMaterial.hpp"

#include <QMatrix4x4>
#include <QSGMaterialShader>
#include <array>
#include <cstring>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

// As in the shaders, std140.
struct Uniforms {
  std::array<float, 16> matrix;
  std::array<float, 4> fill;
  std::array<float, 4> edge;
  float opacity;
  float sheen;
  float progress;
  float width;
};

std::array<float, 4> premultiplied(const QColor& color) {
  const float alpha = color.alphaF();
  return {color.redF() * alpha, color.greenF() * alpha, color.blueF() * alpha, alpha};
}

class Shader : public QSGMaterialShader {
 public:
  Shader() {
    setShaderFileName(VertexStage, u":/peek/blocks/shaders/outline.vert.qsb"_s);
    setShaderFileName(FragmentStage, u":/peek/blocks/shaders/outline.frag.qsb"_s);
  }

  bool updateUniformData(RenderState& state, QSGMaterial* newMaterial, QSGMaterial* /*old*/) override {
    const auto* material = static_cast<const OutlineMaterial*>(newMaterial);
    Uniforms uniforms{.matrix = {},
                      .fill = premultiplied(material->fill),
                      .edge = premultiplied(material->edge),
                      .opacity = state.opacity(),
                      .sheen = material->sheen,
                      .progress = material->progress,
                      .width = material->width};
    const QMatrix4x4 matrix = state.combinedMatrix();
    std::memcpy(uniforms.matrix.data(), matrix.constData(), sizeof(uniforms.matrix));
    std::memcpy(state.uniformData()->data(), &uniforms, sizeof(uniforms));
    return true;
  }
};

}  // namespace

OutlineMaterial::OutlineMaterial() {
  setFlag(Blending);
}

QSGMaterialType* OutlineMaterial::type() const {
  static QSGMaterialType type;
  return &type;
}

QSGMaterialShader* OutlineMaterial::createShader(QSGRendererInterface::RenderMode /*mode*/) const {
  return new Shader;
}

int OutlineMaterial::compare(const QSGMaterial* other) const {
  if (this == other) return 0;
  return this < other ? -1 : 1;
}

}  // namespace peek
