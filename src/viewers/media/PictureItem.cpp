#include "viewers/media/PictureItem.hpp"

#include <QQuickWindow>
#include <QSGImageNode>
#include <algorithm>

namespace peek {
namespace {

constexpr int kColors = 5;  // per side
constexpr int kSmooth = 160;

QImage onlyColors(const QImage& image) {
  // Down to a handful of pixels and up again, which costs less than a blur and looks the same.
  return image.scaled(kColors, kColors, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
      .scaled(kSmooth, kSmooth, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

}  // namespace

PictureItem::PictureItem(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents);
}

void PictureItem::setImage(const QImage& image) {
  if (image_.cacheKey() == image.cacheKey()) return;
  image_ = image;
  isOutdated_ = true;
  Q_EMIT imageChanged();
  update();
}

QSGNode* PictureItem::updatePaintNode(QSGNode* node, UpdatePaintNodeData* /*data*/) {
  if (image_.isNull()) {
    delete node;
    isOutdated_ = true;
    return nullptr;
  }
  auto* picture = static_cast<QSGImageNode*>(node);
  if (picture == nullptr) {
    picture = window()->createImageNode();
    picture->setOwnsTexture(true);
    picture->setFiltering(QSGTexture::Linear);
    picture->setMipmapFiltering(QSGTexture::Linear);
    isOutdated_ = true;
  }
  if (std::exchange(isOutdated_, false)) {
    // Only for pictures that are shown much smaller, because it takes time.
    const bool isShrunk = image_.width() > 2 * width() * window()->effectiveDevicePixelRatio();
    picture->setTexture(window()->createTextureFromImage(
        isBlurred_ ? onlyColors(image_) : image_,
        isShrunk ? QQuickWindow::TextureHasMipmaps : QQuickWindow::CreateTextureOptions()));
  }
  // The middle of it, if the shapes differ.
  const QSizeF whole = picture->texture()->textureSize();
  const QSizeF part = QSizeF(width(), height()).scaled(whole, Qt::KeepAspectRatio);
  picture->setSourceRect(QRectF((whole.width() - part.width()) / 2, (whole.height() - part.height()) / 2,
                                part.width(), part.height()));
  picture->setRect(boundingRect());
  return picture;
}

}  // namespace peek
