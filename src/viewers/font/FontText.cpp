#include "viewers/font/FontText.hpp"

#include <QQuickWindow>
#include <QSGImageNode>
#include <cmath>

namespace peek {

FontText::FontText(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents);
  connect(this, &FontText::changed, this, [this] {
    setImplicitHeight(FontFace::heightFor(size_));
    polish();
  });
}

void FontText::setFont(FontDocument* font) {
  if (font_ == font) return;
  if (font_) disconnect(font_, nullptr, this, nullptr);
  font_ = font;
  if (font_) connect(font_, &FontDocument::lookChanged, this, &QQuickItem::polish);
  image_ = {};
  isOutdated_ = true;
  update();
  Q_EMIT changed();
}

void FontText::updatePolish() {
  if (!font_ || window() == nullptr || width() <= 0) {
    drawing_.cancel();
    return;
  }
  const double ratio = window()->effectiveDevicePixelRatio();
  FontWish wish{.text = text_,
                .pixels = size_ * ratio,
                .width = static_cast<int>(std::ceil(width() * ratio)),
                .color = color_};
  if (glyph_ >= 0) wish.glyph = static_cast<std::uint32_t>(glyph_);
  drawing_ = font_->draw<QImage>(
      this, std::move(wish), [](FontFace& font, const FontWish& each) { return font.draw(each); },
      [this](const QImage& image) {
        image_ = image;
        isOutdated_ = true;
        update();
      });
}

QSGNode* FontText::updatePaintNode(QSGNode* node, UpdatePaintNodeData* /*data*/) {
  if (image_.isNull()) {
    delete node;
    isOutdated_ = true;
    return nullptr;
  }
  auto* picture = static_cast<QSGImageNode*>(node);
  if (picture == nullptr) {
    picture = window()->createImageNode();
    picture->setOwnsTexture(true);
    isOutdated_ = true;
  }
  if (std::exchange(isOutdated_, false)) picture->setTexture(window()->createTextureFromImage(image_));
  picture->setRect(QRectF({0, 0}, QSizeF(image_.size()) / window()->effectiveDevicePixelRatio()));
  return picture;
}

void FontText::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
  QQuickItem::geometryChange(newGeometry, oldGeometry);
  if (newGeometry.width() != oldGeometry.width()) polish();
}

void FontText::itemChange(ItemChange change, const ItemChangeData& data) {
  if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) polish();
  QQuickItem::itemChange(change, data);
}

}  // namespace peek
