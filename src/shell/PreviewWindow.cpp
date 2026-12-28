#include "shell/PreviewWindow.hpp"

#include <QCloseEvent>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QQmlComponent>
#include <QQmlError>
#include <QQuickItem>
#include <QScreen>
#include <algorithm>

#include "core/Trace.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr QSize kLargest(1800, 1200);
constexpr QSize kSmallest(640, 420);
constexpr double kPartOfMonitor = 0.72;

QString sideName(Side side) {
  switch (side) {
    case Side::kText:
      return u"text"_s;
    case Side::kBinary:
      return u"binary"_s;
    case Side::kNone:
      break;
  }
  return {};
}

bool isForShell(Action action) {
  return actionName(action).isEmpty();
}

}  // namespace

PreviewWindow::PreviewWindow(PreviewState& state, const Compositor& compositor, JsonFile& memory) : state_(state), compositor_(compositor), memory_(memory) {
  setFlags(Qt::Window | Qt::FramelessWindowHint);
  setPersistentGraphics(true);
  setPersistentSceneGraph(true);
  setResizeMode(QQuickView::SizeRootObjectToView);
  setMinimumSize(kSmallest);
  resize(openingSize());

  connect(&state_, &PreviewState::moveRequested, this, [this] { startSystemMove(); });
  connect(&state_, &PreviewState::resizeRequested, this, [this](int edges) { startSystemResize(Qt::Edges::fromInt(edges)); });
  connect(&state_, &PreviewState::closeRequested, this, &PreviewWindow::closeRequested);
  if (trace::enabled()) connect(this, &QQuickWindow::frameSwapped, this, &PreviewWindow::traceFrame);
}

PreviewWindow::~PreviewWindow() = default;

void PreviewWindow::load(const QUrl& main) {
  setSource(main);
  for (const QQmlError& error : errors())
    qFatal("%s", qPrintable(error.toString()));
}

void PreviewWindow::present(const Content& content) {
  releaseKeys();
  QQuickItem* viewer = content.viewer == nullptr ? nullptr : viewerFor(*content.viewer);
  // The old viewer lets go of its document first; the session deletes it right after this.
  if (current_ != nullptr && current_ != viewer) {
    current_->setVisible(false);
    current_->setProperty("document", QVariant::fromValue<Document*>(nullptr));
  }
  current_ = viewer;
  if (content.viewer != nullptr) keys_ = content.viewer->keys;
  QString position;
  if (content.count > 1) position = u"%1 / %2"_s.arg(content.index + 1).arg(content.count);
  state_.setContent(content.document, content.name, position, sideName(content.side));
  if (viewer != nullptr) {
    const bool isAgain = !state_.isOpen() && content.document != nullptr && viewer->property("document").value<Document*>() == content.document;
    viewer->setProperty("document", QVariant::fromValue(content.document));
    viewer->setVisible(true);
    if (isAgain) QMetaObject::invokeMethod(viewer, "replay");
  }
  awaitsContent_ = content.document != nullptr;
  if (content.fade) Q_EMIT state_.fadeRequested();
}

void PreviewWindow::open() {
  offered_ = openingSize();
  resize(offered_);
  awaitsFirstFrame_ = true;
  state_.setOpen(true);
  trace::event("show");
  show();
  requestActivate();
}

void PreviewWindow::close() {
  releaseKeys();
  state_.setOpen(false);
  state_.setSettingsOpen(false);
  hide();
}

void PreviewWindow::warmUp() {
  grabWindow();
}

void PreviewWindow::warmUp(const ViewerType& type, Document* document) {
  QQuickItem* viewer = viewerFor(type);
  viewer->setProperty("document", QVariant::fromValue(document));
  viewer->setVisible(true);
  grabWindow();
  viewer->setVisible(false);
  viewer->setProperty("document", QVariant::fromValue<Document*>(nullptr));
}

QJsonObject PreviewWindow::viewState() const {
  if (current_ == nullptr) return {{"zoom"_L1, 1}, {"scroll"_L1, QJsonArray{0, 0}}};
  return {{"zoom"_L1, current_->property("zoom").toDouble()}, {"scroll"_L1, QJsonArray{current_->property("scrollX").toDouble(), current_->property("scrollY").toDouble()}}, {"rotation"_L1, current_->property("turned").toDouble()}};
}

bool PreviewWindow::event(QEvent* event) {
  if (event->type() == QEvent::Close) {
    // Hidden, never destroyed.
    event->ignore();
    Q_EMIT closeRequested();
    return true;
  }
  if (event->type() == QEvent::FocusOut) releaseKeys();
  return QQuickView::event(event);
}

void PreviewWindow::keyPressEvent(QKeyEvent* event) {
  if (state_.settingsOpen()) {
    if (event->key() == Qt::Key_Escape) {
      state_.setSettingsOpen(false);
    } else {
      QQuickView::keyPressEvent(event);
    }
    return;
  }
  // Somebody writes into a field of the viewer.
  if (QQuickItem* item = activeFocusItem(); item != nullptr && item->flags().testFlag(QQuickItem::ItemAcceptsInputMethod)) {
    if (event->key() == Qt::Key_Escape)
      item->setFocus(false);
    else
      QQuickView::keyPressEvent(event);
    return;
  }
  // A control of the viewer takes what it understands, and everything else means the same as always.
  if (const QQuickItem* item = activeFocusItem(); item != nullptr && item != contentItem() && item->isVisible() && item->activeFocusOnTab()) {
    QQuickView::keyPressEvent(event);
    if (event->isAccepted()) return;
  }
  const auto action = KeyMap::find(keys_, *event);
  if (!action) {
    QQuickView::keyPressEvent(event);
    return;
  }
  event->accept();
  if (isForShell(*action)) {
    Q_EMIT actionTriggered(*action, event->isAutoRepeat());
    return;
  }
  if (!event->isAutoRepeat()) pressed_.insert(event->key(), *action);
  act(*action, true, event->isAutoRepeat());
}

void PreviewWindow::keyReleaseEvent(QKeyEvent* event) {
  if (!event->isAutoRepeat() && pressed_.contains(event->key())) act(pressed_.take(event->key()), false, false);
  QQuickView::keyReleaseEvent(event);
}

void PreviewWindow::resizeEvent(QResizeEvent* event) {
  QQuickView::resizeEvent(event);
  if (!isVisible() || !state_.isOpen() || windowStates().testFlag(Qt::WindowFullScreen)) return;
  // Only a size that someone chose counts. The one that it opened with may have been made to fit a smaller
  // monitor.
  if (size() == offered_) return;
  offered_ = {};
  memory_.setValue("windowWidth"_L1, width());
  memory_.setValue("windowHeight"_L1, height());
}

QQuickItem* PreviewWindow::viewerFor(const ViewerType& type) {
  if (QQuickItem* known = viewers_.value(type.name)) return known;
  auto* host = rootObject()->property("viewerHost").value<QQuickItem*>();
  QQmlComponent component(engine(), type.qml);
  auto* viewer = qobject_cast<QQuickItem*>(component.createWithInitialProperties({{u"visible"_s, false}, {u"parent"_s, QVariant::fromValue(host)}}, engine()->rootContext()));
  if (viewer == nullptr) qFatal("%s", qPrintable(component.errorString()));
  viewer->setParent(host);
  viewers_.insert(type.name, viewer);
  return viewer;
}

bool PreviewWindow::act(Action action, bool pressed, bool held) {
  if (current_ == nullptr) return false;
  return QMetaObject::invokeMethod(current_, "act", Q_ARG(QString, actionName(action)), Q_ARG(bool, pressed), Q_ARG(bool, held));
}

void PreviewWindow::releaseKeys() {
  const auto released = std::exchange(pressed_, {});
  for (const Action action : released)
    act(action, false, false);
}

QSize PreviewWindow::openingSize() const {
  QSize monitor = kLargest;
  if (const auto current = compositor_.currentMonitorSize()) {
    monitor = *current;
  } else if (const QScreen* screen = QGuiApplication::primaryScreen()) {
    monitor = screen->size();
  }
  const QSize last(memory_.value("windowWidth"_L1).toInt(), memory_.value("windowHeight"_L1).toInt());
  const QSize wanted = last.isEmpty() ? (monitor * kPartOfMonitor).boundedTo(kLargest) : last.boundedTo(monitor);
  return wanted.expandedTo(kSmallest);
}

void PreviewWindow::traceFrame() {
  if (!isVisible()) return;
  const Document* document = state_.document();
  if (std::exchange(awaitsFirstFrame_, false)) trace::event("first_frame");
  if (!awaitsContent_ || document == nullptr || document->stage() == Document::Stage::kLoading) return;
  awaitsContent_ = false;
  trace::event("content", {{"uri"_L1, QString::fromUtf8(document->info().uri)}});
}

}  // namespace peek
