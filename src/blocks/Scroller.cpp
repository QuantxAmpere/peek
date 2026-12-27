#include "blocks/Scroller.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr double kPixelsPerStep = 90;
constexpr double kAnglePerStep = 120;
constexpr double kApproachTime = 0.045;
constexpr double kGlideTime = 0.325;
constexpr double kHoldVelocity = 1800;
constexpr double kHoldStart = 0.12;
constexpr double kHoldStop = 0.08;
constexpr double kShortPress = 60;
constexpr double kStillVelocity = 12;
constexpr double kJumpViews = 5;
constexpr double kPage = 0.9;  // so that a line or two stay for the eyes

}  // namespace

Scroller::Scroller(QObject* parent) : QObject(parent) {
  connect(&clock_, &FrameClock::tick, this, &Scroller::advance);
}

void Scroller::setItem(QQuickItem* item) {
  if (clock_.item() == item) return;
  clock_.setItem(item);
  Q_EMIT itemChanged();
}

void Scroller::setContent(double length) {
  if (content_ == length) return;
  content_ = length;
  Q_EMIT contentChanged();
  Q_EMIT limitChanged();
  target_ = std::clamp(target_, 0.0, limit());
  setPosition(position_);
}

void Scroller::setView(double length) {
  if (view_ == length) return;
  view_ = length;
  Q_EMIT viewChanged();
  Q_EMIT limitChanged();
  target_ = std::clamp(target_, 0.0, limit());
  setPosition(position_);
}

void Scroller::jumpTo(double position) {
  setMode(Mode::kStill);
  setPosition(position);
}

void Scroller::glideTo(double position) {
  target_ = std::clamp(position, 0.0, limit());
  if (target_ != position_) setMode(Mode::kApproach);
}

void Scroller::wheel(double angle, double pixels, Qt::ScrollPhase phase) {
  if (phase == Qt::ScrollEnd) {
    if (mode_ == Mode::kFollow) setMode(Mode::kGlide);
    return;
  }
  if (pixels != 0) {
    if (mode_ != Mode::kFollow) velocity_ = 0;
    fingerMoved_ -= pixels;
    setMode(Mode::kFollow);
    return;
  }
  if (angle == 0) return;
  // Turning fast adds up: the next step starts where the last one will end.
  const double from = mode_ == Mode::kApproach ? target_ : position_;
  glideTo(from - angle / kAnglePerStep * kPixelsPerStep);
}

void Scroller::hold(int direction) {
  if (direction == holding_) return;
  if (direction != 0) {
    if (mode_ != Mode::kHold) velocity_ = 0;
    holdStart_ = position_;
    holding_ = direction;
    setMode(Mode::kHold);
    return;
  }
  const int was = std::exchange(holding_, 0);
  if (mode_ != Mode::kHold) return;
  if (std::abs(position_ - holdStart_) < kShortPress) glideTo(holdStart_ + was * kShortPress);
}

void Scroller::scrollViews(double count) {
  glideTo((mode_ == Mode::kApproach ? target_ : position_) + count * view_);
}

void Scroller::fling(double velocity) {
  velocity_ = velocity;
  setMode(Mode::kGlide);
}

bool Scroller::act(const QString& name, bool pressed, bool held) {
  if (name == "up"_L1 || name == "down"_L1) {
    const int direction = name == "up"_L1 ? -1 : 1;
    if (!held) hold(pressed ? direction : 0);
    return true;
  }
  const bool isStart = name == "start"_L1;
  if (isStart || name == "end"_L1) {
    if (pressed) goFar(isStart ? 0 : limit());
    return true;
  }
  static const std::map<QString, double> kViews = {
      {u"pageUp"_s, -kPage}, {u"pageDown"_s, kPage}, {u"halfPageUp"_s, -0.5}, {u"halfPageDown"_s, 0.5}};
  const auto views = kViews.find(name);
  if (views == kViews.end()) return false;
  if (pressed) scrollViews(views->second);
  return true;
}

void Scroller::transform(double factor, double shift, double content) {
  const double position = position_ * factor + shift;
  target_ = target_ * factor + shift;
  holdStart_ = holdStart_ * factor + shift;
  const bool isLonger = content_ != content;
  content_ = content;
  target_ = std::clamp(target_, 0.0, limit());
  setPosition(position);
  if (!isLonger) return;
  Q_EMIT contentChanged();
  Q_EMIT limitChanged();
}

void Scroller::advance(double seconds) {
  switch (mode_) {
    case Mode::kStill:
      return;
    case Mode::kApproach:
      setPosition(position_ + (target_ - position_) * (1 - std::exp(-seconds / kApproachTime)));
      if (std::abs(target_ - position_) >= 0.25) return;
      setPosition(target_);
      break;
    case Mode::kFollow: {
      const double moved = std::exchange(fingerMoved_, 0);
      setPosition(position_ + moved);
      // Smoothed, because the events of a touchpad do not come once per frame.
      velocity_ += (moved / seconds - velocity_) * (1 - std::exp(-seconds / 0.03));
      if (moved != 0 || std::abs(velocity_) >= 1) return;
      break;  // the fingers rest
    }
    case Mode::kGlide:
      setPosition(position_ + velocity_ * seconds);
      velocity_ *= std::exp(-seconds / kGlideTime);
      if (std::abs(velocity_) >= kStillVelocity) return;
      break;
    case Mode::kHold: {
      const double wanted = holding_ * kHoldVelocity;
      const double change = kHoldVelocity / (holding_ == 0 ? kHoldStop : kHoldStart) * seconds;
      velocity_ += std::clamp(wanted - velocity_, -change, change);
      setPosition(position_ + velocity_ * seconds);
      if (holding_ != 0 || velocity_ != 0) return;
      break;
    }
  }
  setMode(Mode::kStill);
}

void Scroller::setMode(Mode mode) {
  if (mode_ == mode) return;
  const bool wasMoving = isMoving();
  mode_ = mode;
  if (mode != Mode::kFollow) fingerMoved_ = 0;
  if (isMoving()) {
    clock_.start();
  } else {
    clock_.stop();
  }
  if (isMoving() != wasMoving) Q_EMIT movingChanged();
}

void Scroller::setPosition(double position) {
  const double inside = std::clamp(position, 0.0, limit());
  if (inside != position) velocity_ = 0;  // the end stops without bouncing
  if (inside == position_) return;
  position_ = inside;
  Q_EMIT positionChanged();
}

void Scroller::goFar(double position) {
  if (std::abs(position - position_) > kJumpViews * view_) {
    jumpTo(position);
  } else {
    glideTo(position);
  }
}

}  // namespace peek
