#include "scene/OrbitCamera.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace peek {
namespace {

constexpr double kApproach = 0.06;  // time constants in seconds
constexpr double kReturn = 0.09;
constexpr double kGlide = 0.1;
constexpr double kHoldStart = 0.06;
constexpr double kHoldSpeed = 110;  // degrees per second
constexpr double kDegreesPerPixel = 0.35;
constexpr double kSlowest = 0.5;
constexpr double kMostPitch = 89.5;
constexpr double kMargin = 1.0;
constexpr double kClosest = 0.03;  // radii
constexpr double kFarthest = 6;    // times the distance at which it fits

double follow(double seconds, double constant) {
  return 1 - std::exp(-seconds / constant);
}

double radians(double degrees) {
  return degrees * std::numbers::pi / 180;
}

QVector3D vector(double x, double y, double z) {
  return {static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)};
}

// From the target to the eye.
QVector3D outward(double yaw, double pitch) {
  return vector(std::cos(radians(pitch)) * std::cos(radians(yaw)),
                std::cos(radians(pitch)) * std::sin(radians(yaw)), std::sin(radians(pitch)));
}

QVector3D rightAt(double yaw) {
  return vector(-std::sin(radians(yaw)), std::cos(radians(yaw)), 0);
}

}  // namespace

OrbitCamera::OrbitCamera(QObject* parent) : QObject(parent) {
  connect(&clock_, &FrameClock::tick, this, &OrbitCamera::advance);
}

void OrbitCamera::setItem(QQuickItem* item) {
  if (clock_.item() == item) return;
  clock_.setItem(item);
  Q_EMIT itemChanged();
}

void OrbitCamera::setView(QSizeF size) {
  if (view_ == size) return;
  view_ = size;
  if (fits_) {
    distanceTarget_ = fitDistance(yawTarget_, pitchTarget_);
    distance_ = distanceTarget_;
  }
  Q_EMIT viewChanged();
  Q_EMIT changed();
}

void OrbitCamera::setBounds(const Bounds& bounds) {
  clock_.stop();
  bounds_ = bounds;
  velocity_ = {};
  holding_ = {};
  anchor_ = {};
  fits_ = true;
  isReturning_ = false;
  yawTarget_ = yaw_ = kFirstYaw;
  pitchTarget_ = pitch_ = kFirstPitch;
  target_ = bounds_.center();
  distanceTarget_ = distance_ = fitDistance();
  Q_EMIT changed();
}

void OrbitCamera::adjustBounds(const Bounds& bounds) {
  if (bounds_ == bounds) return;
  bounds_ = bounds;
  if (fits_) {
    const double yaw = isReturning_ ? yawTarget_ : yaw_;
    const double pitch = isReturning_ ? pitchTarget_ : pitch_;
    fit();
    yawTarget_ = yaw;
    pitchTarget_ = pitch;
    distanceTarget_ = fitDistance(yaw, pitch);
    wake();
  }
  Q_EMIT changed();
}

QVector3D OrbitCamera::eye() const {
  return target_ + outward(yaw_, pitch_) * static_cast<float>(distance_);
}

QVector3D OrbitCamera::rayAt(QPointF at) const {
  const double units = unitsPerPixel(1);
  const QPointF fromMiddle = at - QPointF(view_.width() / 2, view_.height() / 2);
  return right() * static_cast<float>(fromMiddle.x() * units) -
         up() * static_cast<float>(fromMiddle.y() * units) - outward(yaw_, pitch_);
}

QVector3D OrbitCamera::right() const {
  return rightAt(yaw_);
}

QVector3D OrbitCamera::up() const {
  return QVector3D::crossProduct(outward(yaw_, pitch_), right());
}

QMatrix4x4 OrbitCamera::matrix() const {
  const double radius = std::max(1e-6, static_cast<double>(bounds_.radius()));
  const double reach =
      std::max(radius * 7, surroundings_) + static_cast<double>((target_ - bounds_.center()).length());
  QMatrix4x4 matrix;
  const double aspect = view_.isEmpty() ? 1 : view_.width() / view_.height();
  matrix.perspective(static_cast<float>(kFieldOfView), static_cast<float>(aspect),
                     static_cast<float>(std::max(distance_ - reach, distance_ * 0.02)),
                     static_cast<float>(distance_ + reach));
  matrix.lookAt(eye(), target_, up());
  return matrix;
}

double OrbitCamera::fitDistance() const {
  return fitDistance(yaw_, pitch_);
}

// The distance at which all corners of the box are in the view.
double OrbitCamera::fitDistance(double yaw, double pitch) const {
  if (bounds_.isEmpty() || view_.isEmpty()) return 1;
  const double vertical = std::tan(radians(kFieldOfView / 2));
  const double horizontal = vertical * view_.width() / view_.height();
  const QVector3D toEye = outward(yaw, pitch);
  const QVector3D side = rightAt(yaw);
  const QVector3D upward = QVector3D::crossProduct(toEye, side);
  const QVector3D half = bounds_.size() / 2;
  double distance = 1e-6;
  for (unsigned int index = 0; index < 8; ++index) {
    const QVector3D corner((index & 1U) != 0 ? half.x() : -half.x(), (index & 2U) != 0 ? half.y() : -half.y(),
                           (index & 4U) != 0 ? half.z() : -half.z());
    const auto along = [&](const QVector3D& axis) {
      return static_cast<double>(QVector3D::dotProduct(corner, axis));
    };
    distance = std::max({distance, along(toEye) + (std::abs(along(side)) * kMargin / horizontal),
                         along(toEye) + (std::abs(along(upward)) * kMargin / vertical)});
  }
  return distance;
}

double OrbitCamera::unitsPerPixel(double distance) const {
  return view_.isEmpty() ? 0 : 2 * distance * std::tan(radians(kFieldOfView / 2)) / view_.height();
}

void OrbitCamera::turnBy(QPointF distance) {
  isReturning_ = false;
  velocity_ = {};
  yaw_ -= distance.x() * kDegreesPerPixel;
  pitch_ += distance.y() * kDegreesPerPixel;
  limit();
  Q_EMIT changed();
}

void OrbitCamera::letGo(QPointF velocity) {
  velocity_ = isAnimated_ ? QPointF(-velocity.x(), velocity.y()) * kDegreesPerPixel : QPointF();
  wake();
}

void OrbitCamera::panBy(QPointF distance) {
  isReturning_ = false;
  fits_ = false;
  const double units = unitsPerPixel(distance_);
  target_ +=
      up() * static_cast<float>(distance.y() * units) - right() * static_cast<float>(distance.x() * units);
  limit();
  Q_EMIT changed();
}

void OrbitCamera::zoomBy(double factor, QPointF at) {
  isReturning_ = false;
  fits_ = false;
  anchor_ = at - QPointF(view_.width() / 2, view_.height() / 2);
  const double closest = std::max(1e-6, static_cast<double>(bounds_.radius()) * kClosest);
  distanceTarget_ =
      std::clamp(distanceTarget_ / factor, closest, std::max(closest, fitDistance() * kFarthest));
  wake();
}

void OrbitCamera::fit() {
  fits_ = true;
  isReturning_ = true;
  velocity_ = {};
  anchor_ = {};
  yawTarget_ = yaw_;
  pitchTarget_ = pitch_;
  distanceTarget_ = fitDistance();
  wake();
}

void OrbitCamera::reset() {
  fit();
  // The short way around.
  yawTarget_ = kFirstYaw + (std::round((yaw_ - kFirstYaw) / 360) * 360);
  pitchTarget_ = kFirstPitch;
  distanceTarget_ = fitDistance(yawTarget_, pitchTarget_);
  wake();
}

void OrbitCamera::hold(int x, int y) {
  if (x != 0 || y != 0) isReturning_ = false;
  holding_ = QPointF(x, y);
  wake();
}

void OrbitCamera::wake() {
  if (isAnimated_ || !holding_.isNull()) {
    clock_.start();
    return;
  }
  // Everything at once.
  applyDistance(distanceTarget_);
  if (isReturning_) {
    yaw_ = yawTarget_;
    pitch_ = pitchTarget_;
    target_ = bounds_.center();
    isReturning_ = false;
  }
  velocity_ = {};
  Q_EMIT changed();
}

void OrbitCamera::limit() {
  const double inside = std::clamp(pitch_, -kMostPitch, kMostPitch);
  if (inside != pitch_) velocity_.setY(0);
  pitch_ = inside;
  // One cannot get lost.
  const QVector3D away = target_ - bounds_.center();
  const float most = bounds_.radius() * 2;
  if (away.length() > most) target_ = bounds_.center() + away.normalized() * most;
}

// What is under the anchor, at the depth of the target, stays there.
void OrbitCamera::applyDistance(double distance) {
  const double shift = unitsPerPixel(distance_) - unitsPerPixel(distance);
  target_ +=
      right() * static_cast<float>(anchor_.x() * shift) - up() * static_cast<float>(anchor_.y() * shift);
  distance_ = distance;
}

void OrbitCamera::advance(double seconds) {
  const double part = follow(seconds, isReturning_ ? kReturn : kApproach);
  // By factors, so that zooming in and out feels the same.
  const double ratio = distanceTarget_ / distance_;
  applyDistance(std::abs(ratio - 1) < 0.0005 ? distanceTarget_ : distance_ * std::pow(ratio, part));

  if (isReturning_) {
    const QVector3D away = bounds_.center() - target_;
    const double left = std::max(std::abs(yawTarget_ - yaw_), std::abs(pitchTarget_ - pitch_));
    const bool isThere = left < 0.02 && away.length() < bounds_.radius() * 0.0005F;
    yaw_ = isThere ? yawTarget_ : yaw_ + ((yawTarget_ - yaw_) * part);
    pitch_ = isThere ? pitchTarget_ : pitch_ + ((pitchTarget_ - pitch_) * part);
    target_ = isThere ? bounds_.center() : target_ + away * static_cast<float>(part);
    if (isThere) isReturning_ = false;
  }

  if (!holding_.isNull()) {
    velocity_ += (holding_ * kHoldSpeed - velocity_) * follow(seconds, kHoldStart);
  } else {
    velocity_ *= std::exp(-seconds / kGlide);
    if (std::hypot(velocity_.x(), velocity_.y()) < kSlowest) velocity_ = {};
  }
  yaw_ += velocity_.x() * seconds;
  pitch_ += velocity_.y() * seconds;
  limit();
  if (velocity_.isNull() && holding_.isNull() && !isReturning_ && distance_ == distanceTarget_) clock_.stop();
  Q_EMIT changed();
}

}  // namespace peek
