#pragma once

#include <QMatrix4x4>
#include <QSGMaterial>
#include <QSGTexture>

namespace peek {

// A picture whose colors are changed while it is drawn; see shaders/tile.frag.
class TileMaterial : public QSGMaterial {
 public:
  QSGMaterialType* type() const override;
  QSGMaterialShader* createShader(QSGRendererInterface::RenderMode mode) const override;
  int compare(const QSGMaterial* other) const override;

  QSGTexture* texture = nullptr;  // belongs to somebody else
  QSGTexture::Filtering filtering = QSGTexture::Linear;
  QMatrix4x4 colors;  // for red, green, blue and 1
};

}  // namespace peek
