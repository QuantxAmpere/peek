#include "blocks/TilePicture.hpp"

namespace peek {

TilePicture::TilePicture() {
  setGeometry(&geometry_);
  setMaterial(&material_);
}

void TilePicture::set(QSGTexture* texture, const QRectF& area, const QRectF& source,
                      QSGTexture::Filtering filtering, const QMatrix4x4& colors) {
  if (material_.texture != texture || material_.filtering != filtering || material_.colors != colors) {
    material_.texture = texture;
    material_.filtering = filtering;
    material_.colors = colors;
    material_.setFlag(QSGMaterial::Blending, texture->hasAlphaChannel());
    markDirty(DirtyMaterial);
  }
  QSGGeometry::updateTexturedRectGeometry(&geometry_, area, texture->convertToNormalizedSourceRect(source));
  markDirty(DirtyGeometry);
}

}  // namespace peek
