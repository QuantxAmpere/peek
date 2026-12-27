#include "viewers/gcode/GcodeItem.hpp"

#include <cmath>
#include <numbers>

#include "theme/Theme.hpp"
#include "viewers/gcode/GcodeRenderer.hpp"

namespace peek {
namespace {

using std::chrono_literals::operator""ms;

constexpr auto kRests = 180ms;

}  // namespace

GcodeItem::GcodeItem(QQuickItem* parent) : SceneItem(parent) {
  rest_.setSingleShot(true);
  rest_.setInterval(kRests);
  connect(&rest_, &QTimer::timeout, this, [this] { update(); });
  colorChange_.setStartValue(0.0);
  colorChange_.setEndValue(1.0);
  connect(&colorChange_, &QVariantAnimation::valueChanged, this, [this] { update(); });
  connect(this, &SceneItem::cameraChanged, this, [this] {
    if (watched_) disconnect(watched_, nullptr, this, nullptr);
    watched_ = camera();
    if (!watched_) return;
    // The base class was connected as well.
    connect(watched_, &OrbitCamera::changed, this, &GcodeItem::moved);
  });
}

void GcodeItem::setPlayer(GcodePlayer* player) {
  if (player_ == player) return;
  if (player_) disconnect(player_, nullptr, this, nullptr);
  player_ = player;
  if (player_) {
    connect(player_, &GcodePlayer::changed, this, &GcodeItem::moved);
    connect(player_, &GcodePlayer::lowestChanged, this, [this] { update(); });
    connect(player_, &GcodePlayer::gcodeChanged, this, &GcodeItem::follow);
  }
  Q_EMIT playerChanged();
  follow();
}

void GcodeItem::follow() {
  if (followed_) disconnect(followed_, nullptr, this, nullptr);
  followed_ = gcode();
  colorChange_.stop();
  if (followed_) {
    connect(followed_, &GcodeDocument::loaded, this, &GcodeItem::adjustCamera);
    connect(followed_, &GcodeDocument::grown, this, [this] { update(); });
    connect(followed_, &GcodeDocument::lookChanged, this, [this] {
      colorChange_.stop();
      update();
    });
    if (camera() != nullptr) camera()->setBounds(followed_->bounds());
  }
  adjustCamera();
  update();
}

void GcodeItem::adjustCamera() {
  if (camera() == nullptr || !followed_) return;
  const Bounds& bounds = followed_->bounds();
  if (bounds.isEmpty()) return;
  const auto& bed = followed_->comments().bed;
  camera()->setSurroundings(static_cast<double>(std::hypot(bed[2] - bed[0], bed[3] - bed[1])) +
                            static_cast<double>(bounds.radius()));
  if (camera()->bounds().isEmpty()) {
    camera()->setBounds(bounds);
  } else {
    camera()->adjustBounds(bounds);
  }
}

void GcodeItem::moved() {
  rest_.start();
  update();
}

void GcodeItem::beginColorChange() {
  colorChange_.setDuration(colorDuration_);
  colorChange_.start();
}

SceneState GcodeItem::scene() const {
  SceneState scene = SceneItem::scene();
  if (!followed_) return scene;
  scene.bed = followed_->comments().bed;
  scene.bedDrawn = static_cast<float>(bedDrawn_);
  // The print stands on the bed, also if its first line is thicker than said.
  scene.bounds.low.setZ(std::min(scene.bounds.low.z(), 0.0F));
  return scene;
}

GcodeItem::State GcodeItem::state() const {
  State state;
  state.scene = scene();
  if (!followed_ || !player_) return state;
  state.model = followed_->model();
  state.look = followed_->look();
  if (const Theme* theme = Theme::instance()) {
    state.before = makePalette(followed_->modeBefore(), theme->palette(), followed_->comments().filaments);
    // As long as the new colors are being computed, the old ones stay.
    const GcodeColorMode mode = state.look ? state.look->mode : GcodeColorMode::kType;
    state.now = makePalette(mode, theme->palette(), followed_->comments().filaments);
  }
  state.colorChange = colorChange_.state() == QAbstractAnimation::Running
                          ? static_cast<float>(colorChange_.currentValue().toDouble())
                          : 1;
  state.time = static_cast<float>(player_->time());
  state.secondsPerSecond = static_cast<float>(1 / player_->speed());
  state.cooled = static_cast<float>(player_->cooled());
  state.heat = player_->cooled() > GcodePlayer::kCooling ? 0 : 1;
  if (state.model && !state.model->layers.empty()) {
    const auto& layers = state.model->layers;
    const auto at = [&](int layer) {
      return layers[std::min(static_cast<std::size_t>(std::max(0, layer)), layers.size() - 1)].start;
    };
    // The purge line has no reason to go away.
    state.lowestStart = player_->lowest() == 0 ? -1 : at(player_->lowest());
    state.upperStart = at(player_->layer());
  }
  state.dimming = static_cast<float>(dimming_);
  state.hiddenTypes = hiddenTypes_;
  state.travels = static_cast<float>(travels_);
  state.hot = hot_;
  if (const auto nozzle = player_->nozzle()) {
    state.nozzleAt = *nozzle;
    state.nozzle = static_cast<float>(nozzle_);
  }
  if (height() > 0)
    state.pixel = static_cast<float>(2 * std::tan(OrbitCamera::kFieldOfView / 2 * std::numbers::pi / 180) /
                                     static_cast<double>(effectiveColorBufferSize().height() > 0
                                                             ? effectiveColorBufferSize().height()
                                                             : height()));
  state.isMoving = rest_.isActive();
  return state;
}

QQuickRhiItemRenderer* GcodeItem::createRenderer() {
  return new GcodeRenderer;
}

}  // namespace peek
