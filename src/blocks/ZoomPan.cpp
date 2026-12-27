#include "blocks/ZoomPan.hpp"

#include <QTransform>
#include <algorithm>
#include <cmath>

namespace peek {
namespace {

constexpr double kApproach = 0.045;  // time constants in seconds
constexpr double kGlide = 0.325;
constexpr double kHoldStart = 0.05;
constexpr double kHoldSpeed = 1800;  // pixels per second
constexpr double kSlowest = 5;

double follow(double seconds, double constant) {
  return 1 - std::exp(-seconds / constant);
}

}  // namespace

ZoomPan::ZoomPan(QObject* parent) : QObject(parent) {
  connect(&clock_, &FrameClock::tick, this, &ZoomPan::advance);
}

void ZoomPan::setItem(QQuickItem* item) {
  if (clock_.item() == item) return;
  clock_.setItem(item);
  Q_EMIT itemChanged();
}

void ZoomPan::setContent(QSizeF size) {
  if (content_ == size) return;
  content_ = size;
  Q_EMIT contentChanged();
  reset();
}

void ZoomPan::setView(QSizeF size) {
  if (view_ == size) return;
  view_ = size;
  if (fits_) {
    zoomTarget_ = fitZoom();
    zoom_ = zoomTarget_;
  }
  keepInside();
  Q_EMIT viewChanged();
  Q_EMIT changed();
}

void ZoomPan::setLargestFit(double zoom) {
  if (largestFit_ == zoom) return;
  largestFit_ = zoom;
  Q_EMIT contentChanged();
  if (fits_) reset();
}

void ZoomPan::reset() {
  clock_.stop();
  angle_ = startQuarters_ * 90;
  angleTarget_ = angle_;
  velocity_ = {};
  holding_ = {};
  anchor_ = {};
  fits_ = true;
  zoom_ = fitZoom();
  zoomTarget_ = zoom_;
  center_ = {content_.width() / 2, content_.height() / 2};
  Q_EMIT changed();
}

QSizeF ZoomPan::turnedContent(double angle) const {
  return QTransform().rotate(angle).mapRect(QRectF(QPointF(), content_)).size();
}

double ZoomPan::fitZoomAt(double angle) const {
  const QSizeF turned = turnedContent(angle);
  if (turned.isEmpty() || view_.isEmpty()) return 1;
  const double zoom = std::min(view_.width() / turned.width(), view_.height() / turned.height());
  return std::min(zoom, largestFit_);
}

double ZoomPan::fitZoom() const {
  return fitZoomAt(angleTarget_);
}

bool ZoomPan::canPan() const {
  const QSizeF shown = turnedContent(angle_) * zoom_;
  return shown.width() > view_.width() + 0.5 || shown.height() > view_.height() + 0.5;
}

void ZoomPan::zoomBy(double factor, QPointF at) {
  zoomTo(zoomTarget_ * factor, at);
}

void ZoomPan::zoomTo(double zoom, QPointF at) {
  fits_ = false;
  velocity_ = {};
  anchor_ = at - QPointF(view_.width() / 2, view_.height() / 2);
  // Something huge may need less than the smallest zoom to fit.
  zoomTarget_ = std::clamp(zoom, std::min(kSmallest, fitZoom()), kLargest * std::max(1.0, fitZoom()));
  wake();
}

void ZoomPan::fit() {
  fits_ = true;
  velocity_ = {};
  anchor_ = {};
  zoomTarget_ = fitZoom();
  wake();
}

void ZoomPan::toggleFit(QPointF at) {
  if (fits_) {
    zoomTo(1, at);
  } else {
    fit();
  }
}

void ZoomPan::turn(int quarters) {
  angleTarget_ += quarters * 90;
  if (fits_) zoomTarget_ = fitZoom();
  anchor_ = {};
  wake();
}

void ZoomPan::dragBy(QPointF distance) {
  velocity_ = {};
  panBy(distance);
  keepInside();
  Q_EMIT changed();
}

void ZoomPan::letGo(QPointF velocity) {
  velocity_ = canPan() && isAnimated_ ? velocity : QPointF();
  wake();
}

void ZoomPan::hold(int x, int y) {
  holding_ = QPointF(x, y);
  wake();
}

void ZoomPan::wake() {
  if (isAnimated_ || !holding_.isNull()) {
    clock_.start();
    return;
  }
  // Everything at once.
  applyZoom(zoomTarget_);
  angle_ = angleTarget_;
  velocity_ = {};
  advance(0);
}

// Moves the content by a distance on the screen.
void ZoomPan::panBy(QPointF distance) {
  center_ -= QTransform().rotate(-angle_).map(distance) / zoom_;
}

// The place under the anchor stays there.
void ZoomPan::applyZoom(double zoom) {
  const QPointF fromMiddle = QTransform().rotate(-angle_).map(anchor_);
  center_ += fromMiddle / zoom_ - fromMiddle / zoom;
  zoom_ = zoom;
}

// What is smaller than the view stays in its middle, and what is larger always covers it.
void ZoomPan::keepInside() {
  if (content_.isEmpty()) return;
  const QPointF middle(content_.width() / 2, content_.height() / 2);
  const QSizeF room = (turnedContent(angle_) * zoom_ - view_) / 2;
  const QPointF offset = QTransform().rotate(angle_).map(center_ - middle) * zoom_;
  const double x = std::max(0.0, room.width());
  const double y = std::max(0.0, room.height());
  const QPointF inside(std::clamp(offset.x(), -x, x), std::clamp(offset.y(), -y, y));
  if (inside.x() != offset.x()) velocity_.setX(0);
  if (inside.y() != offset.y()) velocity_.setY(0);
  if (inside != offset) center_ = middle + QTransform().rotate(-angle_).map(inside) / zoom_;
}

void ZoomPan::advance(double seconds) {
  const double part = follow(seconds, kApproach);
  // By factors, so that zooming in and out feels the same.
  const double ratio = zoomTarget_ / zoom_;
  applyZoom(std::abs(ratio - 1) < 0.0005 ? zoomTarget_ : zoom_ * std::pow(ratio, part));

  const double angleLeft = angleTarget_ - angle_;
  angle_ = std::abs(angleLeft) < 0.05 ? angleTarget_ : angle_ + angleLeft * part;

  if (!holding_.isNull()) {
    velocity_ += (-holding_ * kHoldSpeed - velocity_) * follow(seconds, kHoldStart);
  } else {
    velocity_ *= std::exp(-seconds / kGlide);
  }
  if (holding_.isNull() && std::hypot(velocity_.x(), velocity_.y()) < kSlowest) velocity_ = {};
  if (!velocity_.isNull()) panBy(velocity_ * seconds);
  keepInside();

  const bool isDone =
      zoom_ == zoomTarget_ && angle_ == angleTarget_ && velocity_.isNull() && holding_.isNull();
  if (isDone) {
    // Full turns add up otherwise.
    angle_ = std::fmod(angle_, 360);
    angleTarget_ = angle_;
    clock_.stop();
  }
  Q_EMIT changed();
}

}  // namespace peek
