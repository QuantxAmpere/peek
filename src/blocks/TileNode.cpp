#include "blocks/TileNode.hpp"

namespace peek {
namespace {

constexpr int kCheckerCell = 8;

}  // namespace

TileNode::TileNode(QQuickWindow* window) : window_(window) {
  appendChildNode(&checker_);
  appendChildNode(&content_);
  appendChildNode(&veil_);
  checker_.setFlag(OwnedByParent, false);
  content_.setFlag(OwnedByParent, false);
  veil_.setFlag(OwnedByParent, false);
  checkerGeometry_.setDrawingMode(QSGGeometry::DrawTriangleStrip);
  checker_.setGeometry(&checkerGeometry_);
  checker_.setMaterial(&checkerMaterial_);
  checkerMaterial_.setFiltering(QSGTexture::Nearest);
  checkerMaterial_.setHorizontalWrapMode(QSGTexture::Repeat);
  checkerMaterial_.setVerticalWrapMode(QSGTexture::Repeat);
}

TileNode::~TileNode() {
  removeAllChildNodes();
  content_.removeAllChildNodes();
  veil_.removeAllChildNodes();
}

QSGTexture* TileNode::update(Picture& picture, const QImage& image) {
  if (picture.key != image.cacheKey()) {
    picture.texture.reset(window_->createTextureFromImage(image));
    picture.key = image.cacheKey();
  }
  return picture.texture.get();
}

QSGTexture* TileNode::color(Picture& picture, const QColor& color) {
  const auto key = static_cast<qint64>(color.rgba()) + 1;
  if (picture.key != key) {
    QImage image(1, 1, QImage::Format_ARGB32_Premultiplied);
    image.fill(color);
    picture.texture.reset(window_->createTextureFromImage(image));
    picture.key = key;
  }
  return picture.texture.get();
}

void TileNode::add(QSGTexture* texture, const QRectF& area, const QRectF& source,
                   QSGTexture::Filtering filtering) {
  if (!colors_.isIdentity()) {
    if (used_ == changed_.size()) {
      changed_.push_back(std::make_unique<TilePicture>());
      changed_.back()->setFlag(OwnedByParent, false);
    }
    TilePicture* picture = changed_[used_++].get();
    if (picture->parent() == nullptr) content_.appendChildNode(picture);
    picture->set(texture, area, source, filtering, colors_);
    return;
  }
  if (used_ == images_.size()) {
    images_.emplace_back(window_->createImageNode());
    images_.back()->setFlag(OwnedByParent, false);
  }
  QSGImageNode* image = images_[used_++].get();
  if (image->parent() == nullptr) content_.appendChildNode(image);
  if (image->texture() != texture) image->setTexture(texture);
  if (image->rect() != area) image->setRect(area);
  if (image->sourceRect() != source) image->setSourceRect(source);
  if (image->filtering() != filtering) image->setFiltering(filtering);
}

void TileNode::finishLayer() {
  const auto leave = [this](const auto& nodes, std::size_t from) {
    for (std::size_t i = from; i < nodes.size(); ++i) {
      if (nodes[i]->parent() != nullptr) content_.removeChildNode(nodes[i].get());
    }
  };
  const bool isPlain = colors_.isIdentity();
  leave(images_, isPlain ? used_ : 0);
  leave(changed_, isPlain ? 0 : used_);
}

void TileNode::setVeil(QSGTexture* texture, const QRectF& area, double opacity) {
  if (texture == nullptr || opacity <= 0) {
    veil_.setOpacity(0);
    return;
  }
  if (!veilImage_) {
    veilImage_.reset(window_->createImageNode());
    veilImage_->setFlag(OwnedByParent, false);
    veilImage_->setFiltering(QSGTexture::Linear);
    veil_.appendChildNode(veilImage_.get());
  }
  veilImage_->setTexture(texture);
  veilImage_->setRect(area);
  veil_.setOpacity(opacity);
}

void TileNode::setChecker(const QRectF& area, const QTransform& toScreen, QColor light, QColor dark) {
  if (area.isEmpty()) {
    checkerGeometry_.allocate(0);
    checker_.markDirty(QSGNode::DirtyGeometry);
    return;
  }
  if (light != checkerLight_ || dark != checkerDark_ || !checkerTexture_) {
    checkerLight_ = light;
    checkerDark_ = dark;
    QImage image(2 * kCheckerCell, 2 * kCheckerCell, QImage::Format_RGB32);
    for (int y = 0; y < image.height(); ++y) {
      for (int x = 0; x < image.width(); ++x)
        image.setPixelColor(x, y, (x < kCheckerCell) == (y < kCheckerCell) ? light : dark);
    }
    checkerTexture_.reset(window_->createTextureFromImage(image));
    checkerMaterial_.setTexture(checkerTexture_.get());
    checker_.markDirty(QSGNode::DirtyMaterial);
  }
  checkerGeometry_.allocate(4);
  auto* vertex = checkerGeometry_.vertexDataAsTexturedPoint2D();
  for (const QPointF corner : {area.topLeft(), area.bottomLeft(), area.topRight(), area.bottomRight()}) {
    const QPointF onScreen = toScreen.map(corner) / (2 * kCheckerCell);
    vertex->set(static_cast<float>(corner.x()), static_cast<float>(corner.y()),
                static_cast<float>(onScreen.x()), static_cast<float>(onScreen.y()));
    ++vertex;
  }
  checker_.markDirty(QSGNode::DirtyGeometry);
}

}  // namespace peek
