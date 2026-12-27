#pragma once

#include <QColor>
#include <QMatrix4x4>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGOpacityNode>
#include <QSGTextureMaterial>
#include <map>
#include <memory>
#include <vector>

#include "blocks/TilePicture.hpp"
#include "blocks/TilePlan.hpp"

namespace peek {

// What a TileSurface puts on the screen. Lives on the render thread and owns the textures.
class TileNode : public QSGTransformNode {
 public:
  // A texture for a picture that stays. Replaced when the picture is another one.
  struct Picture {
    qint64 key = 0;
    std::unique_ptr<QSGTexture> texture;
  };

  explicit TileNode(QQuickWindow* window);
  ~TileNode() override;
  Q_DISABLE_COPY_MOVE(TileNode)

  QSGTexture* update(Picture& picture, const QImage& image);
  // A texture that is nothing but a color.
  QSGTexture* color(Picture& picture, const QColor& color);

  // What to do with the colors of the content; nothing by default.
  void setColors(const QMatrix4x4& colors) { colors_ = colors; }

  // The pictures between these two are the content, from bottom to top.
  void startLayer() { used_ = 0; }

  void add(QSGTexture* texture, const QRectF& area, const QRectF& source, QSGTexture::Filtering filtering);
  void finishLayer();

  // A picture on top of everything that disappears.
  void setVeil(QSGTexture* texture, const QRectF& area, double opacity);
  // Squares behind everything that stand still on the screen while the content moves over them.
  void setChecker(const QRectF& area, const QTransform& toScreen, QColor light, QColor dark);

  std::map<TileKey, std::unique_ptr<QSGTexture>> tiles;
  std::map<TileKey, std::unique_ptr<QSGTexture>> previews;
  std::map<int, Picture> overviews;  // by part
  Picture blurredOverview;
  qint64 blurredFrom = 0;
  Picture paper;
  Picture paperEdge;

 private:
  QQuickWindow* window_;
  QSGGeometry checkerGeometry_{QSGGeometry::defaultAttributes_TexturedPoint2D(), 0};
  QSGOpaqueTextureMaterial checkerMaterial_;
  std::unique_ptr<QSGTexture> checkerTexture_;
  QColor checkerLight_;
  QColor checkerDark_;
  QSGGeometryNode checker_;
  QSGNode content_;
  QSGOpacityNode veil_;
  QMatrix4x4 colors_;
  std::vector<std::unique_ptr<QSGImageNode>> images_;
  std::vector<std::unique_ptr<TilePicture>> changed_;  // instead of them, with other colors
  std::size_t used_ = 0;
  std::unique_ptr<QSGImageNode> veilImage_;
};

}  // namespace peek
