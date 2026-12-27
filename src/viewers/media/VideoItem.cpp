#include "viewers/media/VideoItem.hpp"

#include <QQuickWindow>
#include <QSGImageNode>

#include "viewers/media/PictureMaker.hpp"

namespace peek {

VideoItem::VideoItem(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents);
}

void VideoItem::setPlayer(Player* player) {
  if (player_ == player || player == nullptr) return;
  player_ = player;
  connect(player, &Player::pictureChanged, this, &QQuickItem::update);
  Q_EMIT playerChanged();
  tellSize();
}

void VideoItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
  QQuickItem::geometryChange(newGeometry, oldGeometry);
  tellSize();
  update();
}

void VideoItem::setArea(const QRectF& area) {
  if (area_ == area) return;
  area_ = area;
  Q_EMIT areaChanged();
  update();
}

void VideoItem::tellSize() {
  if (player_ && window() != nullptr && width() > 0 && height() > 0)
    player_->setPictureSize((size() * window()->effectiveDevicePixelRatio()).toSize());
}

QSGNode* VideoItem::updatePaintNode(QSGNode* node, UpdatePaintNodeData* /*data*/) {
  PictureMaker* maker = player_ ? player_->pictures() : nullptr;
  const auto picture = maker != nullptr ? maker->take() : std::nullopt;
  if (!picture) {
    delete node;
    return nullptr;
  }
  auto* image = static_cast<QSGImageNode*>(node);
  if (image == nullptr) {
    image = window()->createImageNode();
    image->setOwnsTexture(true);
    image->setFiltering(QSGTexture::Linear);
  }
  // It only wraps the texture, which belongs to the player.
  image->setTexture(
      QNativeInterface::QSGOpenGLTexture::fromNative(picture->texture, window(), picture->size));
  image->setRect(picture->isStill ? area_ : boundingRect());
  return image;
}

}  // namespace peek
