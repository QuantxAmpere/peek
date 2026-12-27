#include "shell/ThunarHider.hpp"

#include <algorithm>
#include <utility>

namespace peek {

ThunarHider::ThunarHider(Ports ports, std::chrono::milliseconds patience, QObject* parent)
    : QObject(parent), ports_(std::move(ports)) {
  patience_.setSingleShot(true);
  patience_.setInterval(patience);
  connect(&patience_, &QTimer::timeout, this, [this] {
    opening_.reset();
    last_.reset();
  });
}

void ThunarHider::fileOpened(ipc::ViewId view, bool comesBack) {
  opening_ = {.view = view, .comesBack = comesBack};
  last_.reset();
  patience_.start();
}

void ThunarHider::windowOpened(const QByteArray& window, const QByteArray& program) {
  if (program.compare("thunar", Qt::CaseInsensitive) == 0) return;
  if (const auto opening = std::exchange(opening_, std::nullopt)) {
    if (!opening->comesBack) {
      ports_.close(opening->view);
      return;
    }
    hidden_.push_back({.view = opening->view, .window = window, .later = {}});
    last_ = opening->view;
    ports_.hide(opening->view);
    return;
  }
  const auto last = std::ranges::find_if(hidden_, [this](const Hidden& each) { return each.view == last_; });
  if (last != hidden_.end()) last->later = window;
}

void ThunarHider::windowClosed(const QByteArray& window) {
  for (Hidden& each : hidden_) {
    if (each.later == window) each.later.clear();
  }
  const auto closed = std::ranges::find(hidden_, window, &Hidden::window);
  if (closed == hidden_.end()) return;
  // The first window was only a picture that is shown while the program starts.
  if (last_ == closed->view && !closed->later.isEmpty()) {
    closed->window = std::exchange(closed->later, {});
    return;
  }
  const ipc::ViewId view = closed->view;
  hidden_.erase(closed);
  ports_.show(view);
}

void ThunarHider::viewGone(ipc::ViewId view) {
  if (opening_ && opening_->view == view) opening_.reset();
  std::erase_if(hidden_, [view](const Hidden& each) { return each.view == view; });
}

void ThunarHider::clientGone(quint64 client) {
  if (opening_ && opening_->view.client == client) opening_.reset();
  std::erase_if(hidden_, [client](const Hidden& each) { return each.view.client == client; });
}

}  // namespace peek
