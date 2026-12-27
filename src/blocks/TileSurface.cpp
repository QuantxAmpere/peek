#include "blocks/TileSurface.hpp"

#include <QQuickWindow>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <tuple>

#include "blocks/TileNode.hpp"

namespace peek {
namespace {

using std::chrono_literals::operator""ms;

constexpr auto kSettles = 40ms;
constexpr auto kRests = 40ms;
constexpr qint64 kCacheLimit = qint64{384} * 1024 * 1024;
constexpr qint64 kPreviewLimit = qint64{64} * 1024 * 1024;
constexpr double kPreviewScreens = 8;
constexpr double kRushing = 3;                               // screens per second
constexpr qint64 kUploadPerFrame = qint64{4} * 1024 * 1024;  // takes 1 to 2 ms
constexpr double kHardPixels = 3;                            // zoom from which on pixels are squares
constexpr int kBlurred = 96;                                 // size of the picture for the reveal
constexpr double kBaseStep = 8192;

bool isUpright(double angle) {
  return std::fmod(std::abs(angle), 90) < 1e-6;
}

QRect wholePart(QSizeF partSize, double scale) {
  return {0, 0, static_cast<int>(std::ceil(partSize.width() * scale)),
          static_cast<int>(std::ceil(partSize.height() * scale))};
}

// The rectangle in pixels that a job draws for a tile: one more on every side, so that no seams show when it
// is enlarged.
QRect withBorder(QRect pixels, QSizeF partSize, double scale) {
  return pixels.adjusted(-1, -1, 1, 1) & wholePart(partSize, scale);
}

QImage blurred(const QImage& overview) {
  return overview.scaled(kBlurred, kBlurred, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

QPointF rounded(QPointF point) {
  return {std::round(point.x()), std::round(point.y())};
}

}  // namespace

TileSurface::TileSurface(QQuickItem* parent)
    : QQuickItem(parent), cache_(kCacheLimit), previews_(kPreviewLimit) {
  setFlag(ItemHasContents);
  settleTimer_.setSingleShot(true);
  settleTimer_.setInterval(kSettles);
  connect(&settleTimer_, &QTimer::timeout, this, &TileSurface::settle);
  restTimer_.setSingleShot(true);
  restTimer_.setInterval(kRests);
  connect(&restTimer_, &QTimer::timeout, this, &TileSurface::settle);
}

void TileSurface::setProvider(TileProvider* provider) {
  if (provider_ == provider) return;
  if (provider_) disconnect(provider_, nullptr, this, nullptr);
  provider_ = provider;
  cache_.clear();
  previews_.clear();
  if (provider_) {
    connect(provider_, &TileProvider::sourceChanged, this, &TileSurface::sourceChanged);
    connect(provider_, &TileProvider::layoutChanged, this, &TileSurface::layoutChanged);
  }
  direction_ = {};
  sourceChanged();
  Q_EMIT providerChanged();
}

void TileSurface::sourceChanged() {
  running_.clear();
  runningPreviews_.clear();
  ++generation_;
  readParts();
  settle();
}

void TileSurface::layoutChanged() {
  const std::vector<TilePart> before = std::move(parts_);
  readParts();
  std::vector<bool> isChanged(parts_.size());
  for (std::size_t i = 0; i < parts_.size(); ++i)
    isChanged[i] = i >= before.size() || before[i].size != parts_[i].size;
  const auto drop = [&](const auto& job) { return isChanged[static_cast<std::size_t>(job.first.part)]; };
  std::erase_if(running_, drop);
  std::erase_if(runningPreviews_, drop);
  cache_.dropParts(isChanged);
  previews_.dropParts(isChanged);
  settle();
}

void TileSurface::readParts() {
  source_ = provider_ ? provider_->source() : nullptr;
  parts_.clear();
  const int count = source_ ? source_->partCount() : 0;
  parts_.reserve(static_cast<std::size_t>(count));
  for (int i = 0; i < count; ++i)
    parts_.push_back({.position = source_->partPosition(i), .size = source_->partSize(i)});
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

void TileSurface::setColors(const QMatrix4x4& colors) {
  if (colors_ == colors) return;
  colors_ = colors;
  update();
  Q_EMIT colorsChanged();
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

void TileSurface::setPaper(const QColor& color) {
  paper_ = color;
  update();
  Q_EMIT paperChanged();
}

void TileSurface::setPaperEdge(const QColor& color) {
  paperEdge_ = color;
  update();
  Q_EMIT paperChanged();
}

void TileSurface::viewMoved() {
  polish();
  update();
  Q_EMIT viewChanged();
}

void TileSurface::settle() {
  settleTimer_.stop();
  restTimer_.stop();
  isRushing_ = false;
  polish();
  update();
}

TileView TileSurface::view() const {
  const double ratio = window() == nullptr ? 1 : window()->effectiveDevicePixelRatio();
  return {.size = size() * ratio, .center = center_, .zoom = zoom_, .angle = angle_, .direction = direction_};
}

bool TileSurface::isOverviewSharp(int part) const {
  return source_->overviewScale(part) == sharpScale_ && !source_->overview(part).isNull();
}

void TileSurface::updatePolish() {
  if (!source_ || window() == nullptr) {
    plan_ = {};
    partPlan_ = {};
    previewPlan_.clear();
    drawn_.clear();
    setSharp(false);
    setBlank(false);
    return;
  }
  plan();
  runJobs();
  collectDrawn();
}

void TileSurface::plan() {
  if (const QPointF moved = center_ - plannedCenter_; !moved.isNull()) {
    direction_ = moved;
    plannedCenter_ = center_;
    // Sharp tiles would be out of sight before they are there, so the small pictures come first.
    const double seconds = sincePlan_.isValid() ? static_cast<double>(sincePlan_.nsecsElapsed()) / 1e9 : 1;
    const TileView now = view();
    const double screens =
        std::max(std::abs(moved.x()) / now.area().width(), std::abs(moved.y()) / now.area().height());
    isRushing_ = screens > kRushing * std::max(seconds, 0.004);
    if (isRushing_) restTimer_.start();
    sincePlan_.start();
  }
  partPlan_ = planParts(parts_, view(), kPreviewScreens);
  planPreviews();
  // While the zoom changes, every frame would want other tiles.
  if (settleTimer_.isActive()) return;
  sharpScale_ = source_->sharpScale(zoom_);
  plan_ = planTiles(parts_, view(), sharpScale_, generation_);
  const auto isNeeded = [this](const TileKey& key) { return !isOverviewSharp(key.part); };
  const auto visibleEnd = plan_.tiles.begin() + static_cast<std::ptrdiff_t>(plan_.visible);
  plan_.visible = static_cast<std::size_t>(std::count_if(plan_.tiles.begin(), visibleEnd, isNeeded));
  std::erase_if(plan_.tiles, std::not_fn(isNeeded));
}

void TileSurface::planPreviews() {
  previewPlan_.clear();
  visiblePreviews_ = 0;
  qint64 bytes = 0;
  for (std::size_t i = 0; i < partPlan_.parts.size(); ++i) {
    const int part = partPlan_.parts[i];
    const double scale = source_->previewScale(part);
    if (scale <= 0 || !source_->overview(part).isNull()) continue;
    const QSize pixels = wholePart(parts_[static_cast<std::size_t>(part)].size, scale).size();
    bytes += qint64{4} * pixels.width() * pixels.height();
    const bool isVisible = i < partPlan_.visible;
    if (bytes > kPreviewLimit && !isVisible) return;
    previewPlan_.push_back({.generation = generation_, .part = part, .scale = scale, .x = 0, .y = 0});
    if (isVisible) ++visiblePreviews_;
  }
}

void TileSurface::runJobs() {
  if (source_->isUnfinished()) return;
  const auto isPlanned = [](const std::vector<TileKey>& plan) {
    return [&plan](const auto& job) { return std::ranges::find(plan, job.first) != plan.end(); };
  };
  std::erase_if(running_, std::not_fn(isPlanned(plan_.tiles)));
  std::erase_if(runningPreviews_, std::not_fn(isPlanned(previewPlan_)));

  // Few at a time, because the order may be another one in the next frame.
  const auto most = static_cast<std::size_t>(std::max(1, provider_->jobs().interactiveThreads() - 1));
  const auto hasRoom = [&] { return running_.size() + runningPreviews_.size() < most; };
  const auto partSize = [this](const TileKey& key) {
    return parts_[static_cast<std::size_t>(key.part)].size;
  };
  const auto startPreviews = [&](std::span<const TileKey> keys) {
    for (const TileKey& key : keys) {
      if (!hasRoom()) return;
      if (!previews_.contains(key) && !runningPreviews_.contains(key))
        render(key, wholePart(partSize(key), key.scale), previews_, runningPreviews_);
    }
  };
  const auto startTiles = [&](std::span<const TileKey> keys) {
    if (settleTimer_.isActive()) return;
    for (const TileKey& key : keys) {
      if (!hasRoom()) return;
      // A heavy page needs all threads for its sharp tiles. The small picture is there much sooner alone.
      if (hasNoPicture(key.part)) continue;
      if (!cache_.contains(key) && !running_.contains(key))
        render(key, withBorder(tilePixels(partSize(key), key), partSize(key), key.scale), cache_, running_);
    }
  };
  const std::span previews(previewPlan_);
  const std::span tiles(plan_.tiles);
  startPreviews(previews.first(visiblePreviews_));
  if (!isRushing_) startTiles(tiles.first(plan_.visible));
  startPreviews(previews.subspan(visiblePreviews_));
  startTiles(isRushing_ ? tiles.first(plan_.visible) : tiles.subspan(plan_.visible));
}

bool TileSurface::hasNoPicture(int part) const {
  const double scale = source_->previewScale(part);
  return scale > 0 && source_->overview(part).isNull() &&
         !previews_.contains({.generation = generation_, .part = part, .scale = scale, .x = 0, .y = 0});
}

void TileSurface::render(const TileKey& key, QRect pixels, TileCache& cache,
                         std::map<TileKey, Job>& running) {
  running.emplace(key, provider_->jobs().run(
                           JobPriority::kInteractive, this,
                           [source = source_, key, pixels](const std::stop_token& stop) {
                             return source->render(key.part, key.scale, pixels, stop);
                           },
                           [this, key, pixels, &cache, &running](QImage image) {
                             running.erase(key);
                             cache.insert(key, std::move(image), pixels);
                             runJobs();  // now, because the next frame is several tiles away
                             polish();
                             update();
                           }));
}

void TileSurface::collectDrawn() {
  cache_.startFrame();
  previews_.startFrame();
  drawn_.clear();
  const QRectF visible = view().area();
  const auto isWaiting = [this](const TileKey& key) { return !cache_.contains(key); };
  const auto shown = std::span(plan_.tiles).first(plan_.visible);
  const bool isComplete = !settleTimer_.isActive() && std::ranges::none_of(shown, isWaiting);
  for (const TileKey& key : plan_.tiles)
    cache_.see(key);
  for (const TileKey& key : previewPlan_)
    previews_.see(key);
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
    std::ranges::sort(drawn_, {}, [this](const TileKey& key) {
      return std::tuple(key.generation, key.scale == sharpScale_, key.scale);
    });
    for (const TileKey& key : drawn_)
      cache_.see(key);
  }
  cache_.trim();
  previews_.trim();
  setSharp(isComplete);
  const auto isMissing = [this](const TileKey& key) { return !previews_.contains(key); };
  setBlank(!isComplete && std::ranges::any_of(std::span(previewPlan_).first(visiblePreviews_), isMissing));
}

void TileSurface::setSharp(bool sharp) {
  if (isSharp_ == sharp) return;
  isSharp_ = sharp;
  Q_EMIT sharpChanged();
}

void TileSurface::setBlank(bool blank) {
  if (isBlank_ == blank) return;
  isBlank_ = blank;
  Q_EMIT blankChanged();
}

// One frame. Runs on the render thread while the GUI thread waits.
class TileSurface::Painter {
 public:
  Painter(TileSurface& surface, TileNode& node)
      : surface_(surface),
        node_(node),
        isOnPixels_(isUpright(surface.angle_) && !surface.settleTimer_.isActive()) {
    const TileSource& source = *surface.source_;
    filtering_ = source.isPixels() && surface.zoom_ > kHardPixels ? QSGTexture::Nearest : QSGTexture::Linear;
    toScreen_ = surface.view().transform();
    if (isOnPixels_) {
      const QPointF origin = toScreen_.map(QPointF());
      const QPointF shift = rounded(origin) - origin;
      toScreen_ *= QTransform::fromTranslate(shift.x(), shift.y());
    }
    // The graphics card counts with few digits, which would show far down in a long document.
    base_ = rounded(surface.center_ / kBaseStep) * kBaseStep;
    toScreen_ = QTransform::fromTranslate(base_.x(), base_.y()) * toScreen_;
  }

  void paint() {
    const double ratio = surface_.window()->effectiveDevicePixelRatio();
    const TileSource& source = *surface_.source_;
    node_.setMatrix(QMatrix4x4(toScreen_ * QTransform::fromScale(1 / ratio, 1 / ratio)));
    std::erase_if(node_.tiles, [this](const auto& each) { return !surface_.cache_.contains(each.first); });
    std::erase_if(node_.previews,
                  [this](const auto& each) { return !surface_.previews_.contains(each.first); });
    std::erase_if(node_.overviews, [&](const auto& each) {
      return each.first >= source.partCount() || source.overview(each.first).isNull();
    });

    node_.setColors(surface_.colors_);
    node_.startLayer();
    if (source.isPaper()) addPaper();
    // First find out which tiles are there, because that decides what has to be below them.
    std::vector<std::pair<TileKey, QSGTexture*>> tiles;
    tiles.reserve(surface_.plan_.tiles.size());
    for (const TileKey& key : surface_.drawn_) {
      if (QSGTexture* texture = textureFor(key, surface_.cache_, node_.tiles))
        tiles.emplace_back(key, texture);
    }
    const bool isCovered = surface_.isSharp_ && tiles.size() == surface_.drawn_.size();
    addWholeParts(isCovered);
    if (isCovered || !source.hasAlpha()) {
      for (const auto& [key, texture] : tiles)
        addTile(key, texture, surface_.cache_);
    }
    if (isCovered) addAhead();
    node_.finishLayer();

    if (surface_.parts_.size() == 1) {
      addVeil();
      const bool hasChecker = source.hasAlpha() && !source.isUnfinished();
      node_.setChecker(hasChecker ? partArea(0) : QRectF(), toScreen_, surface_.checkerLight_,
                       surface_.checkerDark_);
    }
    if (isLeftOver_) QMetaObject::invokeMethod(&surface_, &QQuickItem::update, Qt::QueuedConnection);
  }

 private:
  // Where a part begins for the node.
  QPointF partOrigin(int part) const {
    QPointF position = surface_.parts_[static_cast<std::size_t>(part)].position;
    if (isOnPixels_) position = rounded(position * surface_.zoom_) / surface_.zoom_;
    return position - base_;
  }

  QRectF partArea(int part) const {
    return {partOrigin(part), surface_.parts_[static_cast<std::size_t>(part)].size};
  }

  // Null if there is none yet, or if this frame has uploaded enough already.
  QSGTexture* textureFor(const TileKey& key, TileCache& cache,
                         std::map<TileKey, std::unique_ptr<QSGTexture>>& textures) {
    if (const auto known = textures.find(key); known != textures.end()) return known->second.get();
    Tile* tile = cache.find(key);
    if (tile == nullptr || tile->image.isNull()) return nullptr;
    if (uploaded_ >= kUploadPerFrame) {
      isLeftOver_ = true;
      return nullptr;
    }
    uploaded_ += tile->bytes;
    auto& texture = textures[key];
    texture.reset(surface_.window()->createTextureFromImage(std::exchange(tile->image, {})));
    return texture.get();
  }

  void addTile(const TileKey& key, QSGTexture* texture, TileCache& cache) {
    const TilePart part{.position = partOrigin(key.part),
                        .size = surface_.parts_[static_cast<std::size_t>(key.part)].size};
    const QRectF area = tileArea(part, key);
    const QPointF corner = cache.find(key)->pixels.topLeft();
    const QRectF source((area.topLeft() - part.position) * key.scale - corner, area.size() * key.scale);
    node_.add(texture, area, source, filtering_);
  }

  void addPaper() {
    QSGTexture* paper = node_.color(node_.paper, surface_.paper_);
    QSGTexture* edge = node_.color(node_.paperEdge, surface_.paperEdge_);
    const QRectF pixel(0, 0, 1, 1);
    const double line = surface_.window()->effectiveDevicePixelRatio() / surface_.zoom_;
    for (const int part : visibleParts()) {
      const QRectF area = partArea(part);
      node_.add(edge, area.adjusted(-line, -line, line, line), pixel, QSGTexture::Nearest);
      node_.add(paper, area, pixel, QSGTexture::Nearest);
    }
  }

  // The pictures of whole parts, where the tiles do not cover them.
  void addWholeParts(bool isCovered) {
    for (const int part : visibleParts()) {
      const QImage overview = surface_.source_->overview(part);
      if (overview.isNull() || (isCovered && !surface_.isOverviewSharp(part))) continue;
      const double scale = surface_.source_->overviewScale(part);
      const QSizeF pixels =
          (surface_.parts_[static_cast<std::size_t>(part)].size * scale).boundedTo(QSizeF(overview.size()));
      node_.add(node_.update(node_.overviews[part], overview), partArea(part), QRectF(QPointF(), pixels),
                filtering_);
    }
    if (isCovered) return;
    for (const TileKey& key : std::span(surface_.previewPlan_).first(surface_.visiblePreviews_)) {
      if (QSGTexture* texture = textureFor(key, surface_.previews_, node_.previews))
        node_.add(texture, partArea(key.part),
                  QRectF(QPointF(), surface_.parts_[static_cast<std::size_t>(key.part)].size * key.scale),
                  filtering_);
    }
  }

  // What is not visible yet. Drawing it is what makes Qt upload it, so that nothing has to wait when it
  // comes into view.
  void addAhead() {
    for (const TileKey& key : std::span(surface_.previewPlan_)) {
      if (node_.previews.contains(key)) continue;
      if (QSGTexture* texture = textureFor(key, surface_.previews_, node_.previews))
        node_.add(texture, outside(), QRectF(0, 0, 1, 1), filtering_);
    }
    for (const TileKey& key : std::span(surface_.plan_.tiles).subspan(surface_.plan_.visible)) {
      if (node_.tiles.contains(key)) continue;
      if (QSGTexture* texture = textureFor(key, surface_.cache_, node_.tiles))
        node_.add(texture, outside(), QRectF(0, 0, 1, 1), filtering_);
    }
  }

  // A place that is not in the window.
  QRectF outside() const {
    const double pixel = 1 / surface_.zoom_;
    return {toScreen_.inverted().map(QPointF(-10, -10)), QSizeF(pixel, pixel)};
  }

  void addVeil() {
    const QImage overview = surface_.source_->overview(0);
    const bool hasVeil = surface_.reveal_ < 1 && !surface_.source_->hasAlpha() && !overview.isNull();
    if (hasVeil && node_.blurredFrom != overview.cacheKey()) {
      node_.update(node_.blurredOverview, blurred(overview));
      node_.blurredFrom = overview.cacheKey();
    }
    node_.setVeil(hasVeil ? node_.blurredOverview.texture.get() : nullptr, partArea(0), 1 - surface_.reveal_);
  }

  std::span<const int> visibleParts() const {
    return std::span(surface_.partPlan_.parts).first(surface_.partPlan_.visible);
  }

  TileSurface& surface_;
  TileNode& node_;
  bool isOnPixels_;  // tiles have the pixels of the screen, so they have to lie exactly on them
  QSGTexture::Filtering filtering_ = QSGTexture::Linear;
  QTransform toScreen_;  // from the coordinates of the node
  QPointF base_;         // the place of the content that is zero for the node
  qint64 uploaded_ = 0;
  bool isLeftOver_ = false;
};

QSGNode* TileSurface::updatePaintNode(QSGNode* node, UpdatePaintNodeData* /*data*/) {
  auto* root = static_cast<TileNode*>(node);
  if (!source_ || parts_.empty()) {
    delete root;
    return nullptr;
  }
  if (root == nullptr) root = new TileNode(window());
  Painter(*this, *root).paint();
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
