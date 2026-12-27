#include "blocks/FrameClock.hpp"

#include <algorithm>

namespace peek {
namespace {

constexpr double kFirstFrame = 1.0 / 165;  // there is nothing to measure from yet
constexpr double kLongestStep = 0.05;      // after a stall, go on instead of jumping

}  // namespace

void FrameClock::setItem(QQuickItem* item) {
  if (item_ == item) return;
  if (item_) disconnect(item_, nullptr, this, nullptr);
  item_ = item;
  if (item_) connect(item_, &QQuickItem::windowChanged, this, &FrameClock::setWindow);
  setWindow(item_ ? item_->window() : nullptr);
}

void FrameClock::start() {
  if (running_) return;
  running_ = true;
  sinceLast_.invalidate();
  if (window_) window_->update();
}

void FrameClock::stop() {
  running_ = false;
}

void FrameClock::setWindow(QQuickWindow* window) {
  if (window_) disconnect(window_, nullptr, this, nullptr);
  window_ = window;
  if (window_) connect(window_, &QQuickWindow::afterAnimating, this, &FrameClock::frame);
}

void FrameClock::frame() {
  if (!running_) return;
  double seconds = kFirstFrame;
  if (sinceLast_.isValid())
    seconds = std::min(static_cast<double>(sinceLast_.nsecsElapsed()) / 1e9, kLongestStep);
  sinceLast_.start();
  Q_EMIT tick(seconds);
  if (running_ && window_) window_->update();
}

}  // namespace peek
