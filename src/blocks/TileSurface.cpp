#include "blocks/TileSurface.hpp"

#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGOpacityNode>
#include <QSGTextureMaterial>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>

namespace peek {
namespace {

using std::chrono_literals::operator""ms;

constexpr auto kSettles = 80ms;
constexpr qint64 kCacheLimit = qint64{384} * 1024 * 1024;
constexpr qint64 kUploadPerFrame = qint64{4} * 1024 * 1024;  // takes 1 to 2 ms
constexpr double kHardPixels = 3;                            // zoom from which on pixels are squares
constexpr int kBlurred = 96;                                 // size of the picture for the reveal
constexpr int kCheckerCell = 8;

bool isUpright(double angle) {
  return std::fmod(std::abs(angle), 90) < 1e-6;
}

// The rectangle in pixels that a job draws for a tile: one more on every side, so that no seams show when it
// is enlarged.
QRect withBorder(QRect pixels, QSizeF partSize, double scale) {
  const QRect whole(0, 0, static_cast<int>(std::ceil(partSize.width() * scale)),
                    static_cast<int>(std::ceil(partSize.height() * scale)));
  return pixels.adjusted(-1, -1, 1, 1) & whole;
}

QImage blurred(const QImage& overview) {
  return overview.scaled(kBlurred, kBlurred, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

}  // namespace

// Lives on the render thread. Owns the textures.
class TileSurface::Node : public QSGTransformNode {
 public:
  explicit Node(QQuickWindow* window) : window_(window) {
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

  ~Node() override {
    removeAllChildNodes();
    content_.removeAllChildNodes();
    veil_.removeAllChildNodes();
  }

  Q_DISABLE_COPY_MOVE(Node)

  // A texture for a picture that is always there. Replaced when the picture is another one.
  struct Picture {
    qint64 key = 0;
    std::unique_ptr<QSGTexture> texture;
  };

  QSGTexture* update(Picture& picture, const QImage& image) {
    if (picture.key != image.cacheKey()) {
      picture.texture.reset(window_->createTextureFromImage(image));
      picture.key = image.cacheKey();
    }
    return picture.texture.get();
  }

  void startLayer() { used_ = 0; }

  void add(QSGTexture* texture, const QRectF& area, const QRectF& source, QSGTexture::Filtering filtering) {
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

  void finishLayer() {
    for (std::size_t i = used_; i < images_.size(); ++i) {
      if (images_[i]->parent() != nullptr) content_.removeChildNode(images_[i].get());
    }
  }

  void setVeil(QSGTexture* texture, const QRectF& area, double opacity) {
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

  // Squares that stand still on the screen while the content moves over them.
  void setChecker(const QRectF& area, const QTransform& toScreen, QColor light, QColor dark) {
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

  std::map<TileKey, std::unique_ptr<QSGTexture>> tiles;
  Picture overview;
  Picture blurredOverview;
  qint64 blurredFrom = 0;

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
  std::vector<std::unique_ptr<QSGImageNode>> images_;
  std::size_t used_ = 0;
  std::unique_ptr<QSGImageNode> veilImage_;
};

TileSurface::TileSurface(QQuickItem* parent) : QQuickItem(parent), cache_(kCacheLimit) {
  setFlag(ItemHasContents);
  settleTimer_.setSingleShot(true);
  settleTimer_.setInterval(kSettles);
  connect(&settleTimer_, &QTimer::timeout, this, &TileSurface::settle);
}

void TileSurface::setProvider(TileProvider* provider) {
  if (provider_ == provider) return;
  if (provider_) disconnect(provider_, nullptr, this, nullptr);
  provider_ = provider;
  running_.clear();
  cache_.clear();
  source_.reset();
  if (provider_) connect(provider_, &TileProvider::sourceChanged, this, &TileSurface::sourceChanged);
  sourceChanged();
  Q_EMIT providerChanged();
}

void TileSurface::sourceChanged() {
  source_ = provider_ ? provider_->source() : nullptr;
  running_.clear();
  ++generation_;
  parts_.clear();
  for (int i = 0; source_ && i < source_->partCount(); ++i)
    parts_.push_back({.position = source_->partPosition(i), .size = source_->partSize(i)});
  settle();
}

void TileSurface::setCenter(QPointF center) {
  if (center_ == center) return;
  center_ = center;
  viewMoved();
}

void TileSurface::setZoom(double zoom) {
  if (zoom_ == zoom) return;
  zoom_ = zoom;
  settleTimer_.start();
  viewMoved();
}

void TileSurface::setAngle(double angle) {
  if (angle_ == angle) return;
  angle_ = angle;
  viewMoved();
}

void TileSurface::setReveal(double reveal) {
  if (reveal_ == reveal) return;
  reveal_ = reveal;
  update();
  Q_EMIT revealChanged();
}

void TileSurface::setCheckerLight(const QColor& color) {
  checkerLight_ = color;
  update();
  Q_EMIT checkerChanged();
}

void TileSurface::setCheckerDark(const QColor& color) {
  checkerDark_ = color;
  update();
  Q_EMIT checkerChanged();
}

void TileSurface::viewMoved() {
  polish();
  update();
  Q_EMIT viewChanged();
}

void TileSurface::settle() {
  settleTimer_.stop();
  polish();
  update();
}

TileView TileSurface::view() const {
  const double ratio = window() == nullptr ? 1 : window()->effectiveDevicePixelRatio();
  return {.size = size() * ratio, .center = center_, .zoom = zoom_, .angle = angle_, .direction = {}};
}

void TileSurface::updatePolish() {
  if (!source_ || window() == nullptr) {
    plan_ = {};
    drawn_.clear();
    setSharp(false);
    return;
  }
  // While the zoom changes, every frame would want other tiles.
  if (!settleTimer_.isActive()) {
    sharpScale_ = source_->sharpScale(zoom_);
    TileView wanted = view();
    wanted.direction = center_ - plannedCenter_;
    plannedCenter_ = center_;
    const bool isInOverview = parts_.size() == 1 && source_->overviewScale(0) == sharpScale_;
    plan_ = isInOverview ? TilePlan{} : planTiles(parts_, wanted, sharpScale_, generation_);
    runJobs();
  }
  collectDrawn();
}

void TileSurface::runJobs() {
  std::erase_if(running_, [this](const auto& each) {
    return std::ranges::find(plan_.tiles, each.first) == plan_.tiles.end();
  });
  // Few at a time, because the order may be another one in the next frame.
  const auto most = static_cast<std::size_t>(std::max(1, provider_->jobs().interactiveThreads() - 1));
  for (const TileKey& key : plan_.tiles) {
    if (running_.size() >= most) return;
    if (cache_.contains(key) || running_.contains(key)) continue;
    const QSizeF partSize = parts_[static_cast<std::size_t>(key.part)].size;
    const QRect pixels = withBorder(tilePixels(partSize, key), partSize, key.scale);
    running_.emplace(key, provider_->jobs().run(
                              JobPriority::kInteractive, this,
                              [source = source_, key, pixels](const std::stop_token& stop) {
                                return source->render(key.part, key.scale, pixels, stop);
                              },
                              [this, key, pixels](QImage image) {
                                running_.erase(key);
                                cache_.insert(key, std::move(image), pixels);
                                polish();
                                update();
                              }));
  }
}

void TileSurface::collectDrawn() {
  cache_.startFrame();
  drawn_.clear();
  const QRectF visible = view().area();
  const auto isWaiting = [this](const TileKey& key) { return !cache_.contains(key); };
  const bool isZooming = settleTimer_.isActive();
  const auto shown = std::span(plan_.tiles).first(plan_.visible);
  const bool isComplete = !isZooming && std::ranges::none_of(shown, isWaiting);
  for (const TileKey& key : shown)
    cache_.see(key);
  if (isComplete) {
    drawn_.assign(shown.begin(), shown.end());
    cache_.dropOtherGenerations(generation_);
  } else if (!source_->hasAlpha()) {
    // Everything that covers a piece of the view, the sharpest on top.
    for (const auto& [key, tile] : cache_.tiles()) {
      if (static_cast<std::size_t>(key.part) >= parts_.size()) continue;
      if (tileArea(parts_[static_cast<std::size_t>(key.part)], key).intersects(visible))
        drawn_.push_back(key);
    }
    std::ranges::sort(drawn_, {}, [](const TileKey& key) { return std::pair(key.generation, key.scale); });
    for (const TileKey& key : drawn_)
      cache_.see(key);
  }
  cache_.trim();
  setSharp(isComplete);
}

void TileSurface::setSharp(bool sharp) {
  if (isSharp_ == sharp) return;
  isSharp_ = sharp;
  Q_EMIT sharpChanged();
}

QSGNode* TileSurface::updatePaintNode(QSGNode* node, UpdatePaintNodeData* /*data*/) {
  auto* root = static_cast<Node*>(node);
  const QImage overview = source_ ? source_->overview(0) : QImage();
  if (overview.isNull()) {
    delete root;
    return nullptr;
  }
  if (root == nullptr) root = new Node(window());

  const double ratio = window()->effectiveDevicePixelRatio();
  QTransform toScreen = view().transform();
  // Tiles have the pixels of the screen, so they have to lie exactly on them.
  if (isUpright(angle_) && !settleTimer_.isActive()) {
    const QPointF origin = toScreen.map(QPointF());
    const QPointF shift = QPointF(std::round(origin.x()), std::round(origin.y())) - origin;
    toScreen *= QTransform::fromTranslate(shift.x(), shift.y());
  }
  root->setMatrix(QMatrix4x4(toScreen * QTransform::fromScale(1 / ratio, 1 / ratio)));

  std::erase_if(root->tiles, [this](const auto& each) { return !cache_.contains(each.first); });

  const auto filtering =
      source_->isPixels() && zoom_ > kHardPixels ? QSGTexture::Nearest : QSGTexture::Linear;
  const QRectF whole(parts_[0].position, parts_[0].size);
  root->startLayer();

  // Textures for what is drawn, and as many of those ahead as fit into this frame.
  qint64 uploaded = 0;
  bool isLeftOver = false;
  const auto textureFor = [&](const TileKey& key) -> QSGTexture* {
    const auto known = root->tiles.find(key);
    if (known != root->tiles.end()) return known->second.get();
    TileCache::Tile* tile = cache_.find(key);
    if (tile == nullptr || tile->image.isNull()) return nullptr;
    if (uploaded >= kUploadPerFrame) {
      isLeftOver = true;
      return nullptr;
    }
    uploaded += tile->bytes;
    auto& texture = root->tiles[key];
    texture.reset(window()->createTextureFromImage(std::exchange(tile->image, {})));
    return texture.get();
  };
  std::vector<std::pair<TileKey, QSGTexture*>> textures;
  textures.reserve(drawn_.size());
  for (const TileKey& key : drawn_) {
    if (QSGTexture* texture = textureFor(key)) textures.emplace_back(key, texture);
  }
  const bool isCovered = isSharp_ && textures.size() == drawn_.size() && !drawn_.empty();
  if (!isCovered)
    root->add(root->update(root->overview, overview), whole, QRectF(QPointF(), overview.size()), filtering);
  if (isCovered || !source_->hasAlpha()) {
    for (const auto& [key, texture] : textures) {
      const TilePart& part = parts_[static_cast<std::size_t>(key.part)];
      const QRectF area = tileArea(part, key);
      const QPointF corner = cache_.find(key)->pixels.topLeft();
      const QRectF source((area.topLeft() - part.position) * key.scale - corner, area.size() * key.scale);
      root->add(texture, area, source, filtering);
    }
  }
  root->finishLayer();

  const bool hasVeil = reveal_ < 1 && !source_->hasAlpha();
  if (hasVeil && root->blurredFrom != overview.cacheKey()) {
    root->update(root->blurredOverview, blurred(overview));
    root->blurredFrom = overview.cacheKey();
  }
  root->setVeil(hasVeil ? root->blurredOverview.texture.get() : nullptr, whole, 1 - reveal_);
  root->setChecker(source_->hasAlpha() && !source_->isUnfinished() ? whole : QRectF(), toScreen,
                   checkerLight_, checkerDark_);

  if (isLeftOver) QMetaObject::invokeMethod(this, &QQuickItem::update, Qt::QueuedConnection);
  return root;
}

void TileSurface::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
  QQuickItem::geometryChange(newGeometry, oldGeometry);
  viewMoved();
}

void TileSurface::itemChange(ItemChange change, const ItemChangeData& data) {
  if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) polish();
  QQuickItem::itemChange(change, data);
}

}  // namespace peek
