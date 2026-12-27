#include "blocks/TileMaterial.hpp"

#include <QSGMaterialShader>
#include <array>
#include <cstring>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

// As in the shaders, std140.
struct Uniforms {
  std::array<float, 16> matrix;
  std::array<float, 16> colors;
  float opacity;
};

class Shader : public QSGMaterialShader {
 public:
  Shader() {
    setShaderFileName(VertexStage, u":/peek/blocks/shaders/tile.vert.qsb"_s);
    setShaderFileName(FragmentStage, u":/peek/blocks/shaders/tile.frag.qsb"_s);
  }

  bool updateUniformData(RenderState& state, QSGMaterial* newMaterial, QSGMaterial* /*old*/) override {
    const auto* material = static_cast<const TileMaterial*>(newMaterial);
    Uniforms uniforms{.matrix = {}, .colors = {}, .opacity = state.opacity()};
    const QMatrix4x4 matrix = state.combinedMatrix();
    std::memcpy(uniforms.matrix.data(), matrix.constData(), sizeof(uniforms.matrix));
    std::memcpy(uniforms.colors.data(), material->colors.constData(), sizeof(uniforms.colors));
    std::memcpy(state.uniformData()->data(), &uniforms, sizeof(uniforms));
    return true;
  }

  void updateSampledImage(RenderState& state, int /*binding*/, QSGTexture** texture, QSGMaterial* newMaterial,
                          QSGMaterial* /*old*/) override {
    const auto* material = static_cast<const TileMaterial*>(newMaterial);
    material->texture->setFiltering(material->filtering);
    material->texture->commitTextureOperations(state.rhi(), state.resourceUpdateBatch());
    *texture = material->texture;
  }
};

}  // namespace

QSGMaterialType* TileMaterial::type() const {
  static QSGMaterialType type;
  return &type;
}

QSGMaterialShader* TileMaterial::createShader(QSGRendererInterface::RenderMode /*mode*/) const {
  return new Shader;
}

int TileMaterial::compare(const QSGMaterial* other) const {
  if (this == other) return 0;
  return this < other ? -1 : 1;
}

}  // namespace peek
