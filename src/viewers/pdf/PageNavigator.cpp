#include "viewers/pdf/PageNavigator.hpp"

#include <algorithm>
#include <cmath>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;

constexpr double kZoomTime = 0.045;
constexpr double kWidest = 1100;  // pixels of the interface that a page gets when it fits the width
constexpr double kWheelStep = 1.1;

}  // namespace

PageNavigator::PageNavigator(QObject* parent) : QObject(parent) {
  connect(&clock_, &FrameClock::tick, this, &PageNavigator::advance);
  connect(&vertical_, &Scroller::positionChanged, this, &PageNavigator::hasMoved);
  connect(&horizontal_, &Scroller::positionChanged, this, &PageNavigator::hasMoved);
}

void PageNavigator::setItem(QQuickItem* item) {
  if (clock_.item() == item) return;
  clock_.setItem(item);
  vertical_.setItem(item);
  horizontal_.setItem(item);
  Q_EMIT itemChanged();
}

void PageNavigator::setDocument(PdfDocument* document) {
  if (document_ == document) return;
  if (document_) disconnect(document_, nullptr, this, nullptr);
  document_ = document;
  clock_.stop();
  vertical_.hold(0);
  horizontal_.hold(0);
  isPlaced_ = false;
  layout_ = {};
  if (document_) connect(document_, &PdfDocument::layoutChanged, this, &PageNavigator::readLayout);
  readLayout();
  Q_EMIT documentChanged();
}

void PageNavigator::setView(QSizeF size) {
  if (view_ == size) return;
  const PagePlace before = place();
  view_ = size;
  if (isPlaced_ && fit_ != Fit::kFree) {
    applyPlace(before);
  } else if (isPlaced_) {
    // The middle of the page stays in the middle.
    const double middle = center().x();
    vertical_.setView(view_.height());
    horizontal_.setView(view_.width());
    horizontal_.jumpTo((middle + layout_.width() / 2) * zoom_ - view_.width() / 2);
  }
  readLayout();
  Q_EMIT viewChanged();
}

void PageNavigator::setRatio(double ratio) {
  if (ratio_ == ratio || ratio <= 0) return;
  const PagePlace before = place();
  ratio_ = ratio;
  if (isPlaced_) applyPlace(before);
  Q_EMIT viewChanged();
}

void PageNavigator::readLayout() {
  if (!document_ || document_->layout().isEmpty() || view_.isEmpty()) return;
  if (!isPlaced_) {
    layout_ = document_->layout();
    isPlaced_ = true;
    applyPlace(document_->place());
    return;
  }
  if (layout_.sizes() == document_->layout().sizes()) return;
  // The page at the upper edge stays there, whatever happens above it.
  const PagePlace before = place();
  const double middle = center().x();
  layout_ = document_->layout();
  isChanging_ = true;
  const double top = (layout_.top(before.page) + before.offset * layout_.size(before.page).height()) * zoom_;
  vertical_.transform(1, top - vertical_.position(), layout_.height() * zoom_);
  horizontal_.setContent(layout_.width() * zoom_);
  horizontal_.jumpTo((middle + layout_.width() / 2) * zoom_ - view_.width() / 2);
  isChanging_ = false;
  hasMoved();
}

void PageNavigator::applyPlace(const PagePlace& place) {
  isChanging_ = true;
  clock_.stop();
  const int page = std::clamp(place.page, 0, layout_.count() - 1);
  fit_ = Fit::kWidth;
  if (place.zoom < 0) fit_ = Fit::kPage;
  if (place.zoom > 0) fit_ = Fit::kFree;
  zoom_ = fit_ == Fit::kFree ? std::clamp(place.zoom, kSmallest, kLargest) * unit() : fitZoom(fit_, page);
  zoomTarget_ = zoom_;
  PdfDocument::rememberSheet(fitZoom(Fit::kWidth, page) * layout_.size(page).width(), view_.height(), unit());
  vertical_.setView(view_.height());
  vertical_.setContent(layout_.height() * zoom_);
  horizontal_.setView(view_.width());
  horizontal_.setContent(layout_.width() * zoom_);
  // Offset 0 of the first page includes the gap above it.
  const bool isStart = page == 0 && place.offset <= 0;
  vertical_.jumpTo(isStart ? 0 : (layout_.top(page) + place.offset * layout_.size(page).height()) * zoom_);
  horizontal_.jumpTo(horizontal_.limit() / 2);
  isChanging_ = false;
  hasMoved();
}

PagePlace PageNavigator::place() const {
  if (layout_.isEmpty()) return {};
  const double top = vertical_.position() / zoom_;
  const int page = layout_.pageAt(top);
  PagePlace place{.page = page, .offset = (top - layout_.top(page)) / layout_.size(page).height(), .zoom = 0};
  if (fit_ == Fit::kPage) place.zoom = -1;
  if (fit_ == Fit::kFree) place.zoom = zoomTarget_ / unit();
  return place;
}

QPointF PageNavigator::center() const {
  const auto along = [this](const Scroller& scroller) {
    return scroller.limit() > 0 ? (scroller.position() + scroller.view() / 2) / zoom_
                                : scroller.content() / 2 / zoom_;
  };
  return {along(horizontal_) - layout_.width() / 2, along(vertical_)};
}

QPointF PageNavigator::contentAt(QPointF at) const {
  return center() + (at - QPointF(view_.width() / 2, view_.height() / 2)) / zoom_;
}

int PageNavigator::currentPage() const {
  return layout_.pageAt(center().y());
}

double PageNavigator::fitZoom(Fit fit, int page) const {
  const QSizeF size = layout_.size(page);
  const double width = view_.width() / size.width();
  if (fit == Fit::kPage) return std::min(width, view_.height() / (size.height() + 2 * PageLayout::kGap));
  return std::min(width, kWidest * ratio_ / size.width());
}

double PageNavigator::wholePagePosition(int page, double zoom) const {
  return (layout_.top(page) + layout_.size(page).height() / 2) * zoom - view_.height() / 2;
}

void PageNavigator::applyZoom(double zoom) {
  const QPointF there = contentAt(anchor_);
  const double factor = zoom / zoom_;
  zoom_ = zoom;
  isChanging_ = true;
  const auto apply = [&](Scroller& scroller, double place, double at, double content) {
    const double position = place * zoom - at;
    scroller.transform(factor, position - scroller.position() * factor, content * zoom);
  };
  apply(vertical_, there.y(), anchor_.y(), layout_.height());
  apply(horizontal_, there.x() + layout_.width() / 2, anchor_.x(), layout_.width());
  isChanging_ = false;
  hasMoved();
}

void PageNavigator::zoomTo(double zoom, QPointF at) {
  if (layout_.isEmpty()) return;
  anchor_ = at;
  zoomTarget_ = zoom;
  if (!isAnimated_) {
    applyZoom(zoom);
  } else {
    clock_.start();
  }
}

void PageNavigator::zoomToPosition(double zoom, double position) {
  const double factor = zoom / zoom_;
  const double limit = std::max(0.0, layout_.height() * zoom - view_.height());
  position = std::clamp(position, 0.0, limit);
  if (std::abs(factor - 1) < 0.001) {
    vertical_.glideTo(position);
    return;
  }
  // The one place that has to stand still to end up there.
  zoomTo(zoom, {view_.width() / 2, (position - vertical_.position() * factor) / (factor - 1)});
}

void PageNavigator::zoomBy(double factor, QPointF at) {
  fit_ = Fit::kFree;
  zoomTo(std::clamp(zoomTarget_ * factor, kSmallest * unit(), kLargest * unit()), at);
}

void PageNavigator::fitWidth() {
  if (layout_.isEmpty()) return;
  fit_ = Fit::kWidth;
  zoomTo(fitZoom(fit_, currentPage()), {view_.width() / 2, 0});
}

void PageNavigator::toggleWhole(QPointF at) {
  if (layout_.isEmpty()) return;
  const QPointF there = contentAt(at);
  const int page = layout_.pageAt(there.y());
  if (fit_ == Fit::kPage) {
    fit_ = Fit::kWidth;
    const double zoom = fitZoom(fit_, page);
    zoomToPosition(zoom, there.y() * zoom - view_.height() / 2);
  } else {
    fit_ = Fit::kPage;
    const double zoom = fitZoom(fit_, page);
    zoomToPosition(zoom, wholePagePosition(page, zoom));
  }
}

void PageNavigator::goTo(int page, double top) {
  if (page < 0 || page >= layout_.count()) return;
  const double position = (layout_.top(page) + top - PageLayout::kGap) * zoom_;
  if (std::abs(position - vertical_.position()) > 5 * view_.height()) {
    vertical_.jumpTo(position);
  } else {
    vertical_.glideTo(position);
  }
}

void PageNavigator::turnPage(int direction) {
  const int page = std::clamp(currentPage() + direction, 0, layout_.count() - 1);
  vertical_.glideTo(wholePagePosition(page, zoom_));
}

void PageNavigator::dragBy(QPointF distance) {
  vertical_.jumpTo(vertical_.position() - distance.y());
  horizontal_.jumpTo(horizontal_.position() - distance.x());
}

void PageNavigator::letGo(QPointF velocity) {
  if (!isAnimated_) return;
  vertical_.fling(-velocity.y());
  horizontal_.fling(-velocity.x());
}

void PageNavigator::act(const QString& name, bool pressed, bool held) {
  if (layout_.isEmpty()) return;
  const QPointF middle(view_.width() / 2, view_.height() / 2);
  if (name == "left"_L1 || name == "right"_L1) {
    const int direction = name == "left"_L1 ? -1 : 1;
    if (!held) horizontal_.hold(pressed ? direction : 0);
  } else if (pressed && fit_ == Fit::kPage && (name == "pageUp"_L1 || name == "pageDown"_L1)) {
    turnPage(name == "pageUp"_L1 ? -1 : 1);
  } else if (vertical_.act(name, pressed, held) || !pressed) {
    return;
  } else if (name == "zoomIn"_L1) {
    zoomBy(kWheelStep, middle);
  } else if (name == "zoomOut"_L1) {
    zoomBy(1 / kWheelStep, middle);
  } else if (name == "zoomReset"_L1) {
    fitWidth();
  }
}

void PageNavigator::advance(double seconds) {
  const double left = std::log(zoomTarget_ / zoom_);
  if (std::abs(left) < 0.001) {
    clock_.stop();
    applyZoom(zoomTarget_);
    return;
  }
  applyZoom(zoom_ * std::exp(left * (1 - std::exp(-seconds / kZoomTime))));
}

void PageNavigator::hasMoved() {
  if (isChanging_) return;
  if (document_ && isPlaced_) document_->moveTo(place(), currentPage());
  Q_EMIT moved();
}

}  // namespace peek
