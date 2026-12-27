#include "scene/SceneItem.hpp"

namespace peek {

SceneItem::SceneItem(QQuickItem* parent) : QQuickRhiItem(parent) {
  setSampleCount(4);
  setAlphaBlending(false);
}

void SceneItem::setCamera(OrbitCamera* camera) {
  if (camera_ == camera) return;
  if (camera_) disconnect(camera_, nullptr, this, nullptr);
  camera_ = camera;
  if (camera_) connect(camera_, &OrbitCamera::changed, this, [this] { update(); });
  Q_EMIT cameraChanged();
  update();
}

void SceneItem::setGround(double opacity) {
  state_.groundOpacity = static_cast<float>(opacity);
  Q_EMIT groundChanged();
  update();
}

void SceneItem::setSweep(double sweep) {
  state_.sweep = static_cast<float>(sweep);
  Q_EMIT groundChanged();
  update();
}

void SceneItem::setColor(QColor& color, const QColor& value) {
  if (color == value) return;
  color = value;
  Q_EMIT colorsChanged();
  update();
}

SceneState SceneItem::scene() const {
  SceneState state = state_;
  if (!camera_) return state;
  state.matrix = camera_->matrix();
  state.eye = camera_->eye();
  state.right = camera_->right();
  state.up = camera_->up();
  state.bounds = camera_->bounds();
  return state;
}

}  // namespace peek
