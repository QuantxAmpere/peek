#include "ui/FileIcon.hpp"

#include <QQuickWindow>
#include <QSGImageNode>
#include <cmath>

#include "ui/FileIcons.hpp"

namespace peek {

FileIcon::FileIcon(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents);
  if (const FileIcons* icons = FileIcons::instance())
    connect(icons, &FileIcons::ready, this, &FileIcon::refresh);
}

void FileIcon::setMimeType(const QString& type) {
  if (mimeType_ == type) return;
  mimeType_ = type;
  Q_EMIT mimeTypeChanged();
  refresh();
}

void FileIcon::refresh() {
  FileIcons* icons = FileIcons::instance();
  if (icons == nullptr || window() == nullptr || width() <= 0) return;
  const int pixels = static_cast<int>(std::lround(width() * window()->effectiveDevicePixelRatio()));
  const QImage image = mimeType_.isEmpty() ? QImage() : icons->find(mimeType_, pixels);
  if (image.cacheKey() == image_.cacheKey()) return;
  image_ = image;
  imageChanged_ = true;
  update();
}

QSGNode* FileIcon::updatePaintNode(QSGNode* node, UpdatePaintNodeData* /*data*/) {
  if (image_.isNull()) {
    delete node;
    imageChanged_ = true;
    return nullptr;
  }
  auto* picture = static_cast<QSGImageNode*>(node);
  if (picture == nullptr) {
    picture = window()->createImageNode();
    picture->setOwnsTexture(true);
    picture->setFiltering(QSGTexture::Linear);
    imageChanged_ = true;
  }
  if (std::exchange(imageChanged_, false)) picture->setTexture(window()->createTextureFromImage(image_));
  const double ratio = window()->effectiveDevicePixelRatio();
  const QSizeF size = QSizeF(image_.size()) / ratio;
  picture->setRect(
      QRectF((width() - size.width()) / 2, (height() - size.height()) / 2, size.width(), size.height()));
  return picture;
}

void FileIcon::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
  QQuickItem::geometryChange(newGeometry, oldGeometry);
  refresh();
  update();
}

void FileIcon::itemChange(ItemChange change, const ItemChangeData& data) {
  if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) refresh();
  QQuickItem::itemChange(change, data);
}

}  // namespace peek
