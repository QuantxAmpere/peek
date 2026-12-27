#pragma once

#include <QMatrix4x4>
#include <QRectF>
#include <QSGGeometryNode>

#include "blocks/TileMaterial.hpp"

namespace peek {

// Like QSGImageNode, a picture in a rectangle, but with other colors.
class TilePicture : public QSGGeometryNode {
 public:
  TilePicture();

  // `source` is the part of the picture that is seen, in its pixels.
  void set(QSGTexture* texture, const QRectF& area, const QRectF& source, QSGTexture::Filtering filtering,
           const QMatrix4x4& colors);

 private:
  QSGGeometry geometry_{QSGGeometry::defaultAttributes_TexturedPoint2D(), 4};
  TileMaterial material_;
};

}  // namespace peek
