#pragma once

#include <QHash>
#include <QQuickView>
#include <QSet>
#include <cstdint>

#include "core/JsonFile.hpp"
#include "session/Session.hpp"
#include "shell/Compositor.hpp"
#include "shell/KeyMap.hpp"
#include "shell/PreviewState.hpp"

namespace peek {

// The one window. It is hidden and shown, never destroyed, and keeps one instance of each viewer.
class PreviewWindow : public QQuickView, public PreviewSurface {
  Q_OBJECT

 public:
  // `memory` keeps the size of the window.
  PreviewWindow(PreviewState& state, const Compositor& compositor, JsonFile& memory);
  ~PreviewWindow() override;
  Q_DISABLE_COPY_MOVE(PreviewWindow)

  void load(const QUrl& main);

  void present(const Content& content) override;
  void open() override;
  void close() override;

  // Creates the viewer ahead of time and draws it once, so that its shaders are ready.
  void warmUp();
  void warmUp(const ViewerType& type, Document* document);

  // Zoom and scroll position, for `peek --state`.
  QJsonObject viewState() const;

  // The current viewer's QML.
  QQuickItem* viewer() const { return current_; }

 Q_SIGNALS:
  // A key that is not for the viewer. `held` is a repetition.
  void actionTriggered(peek::Action action, bool held);
  void closeRequested();

 protected:
  bool event(QEvent* event) override;
  void keyPressEvent(QKeyEvent* event) override;
  void keyReleaseEvent(QKeyEvent* event) override;
  void resizeEvent(QResizeEvent* event) override;

 private:
  QQuickItem* viewerFor(const ViewerType& type);
  bool act(Action action, bool pressed, bool held);
  void releaseKeys();
  QSize openingSize() const;
  void traceFrame();

  PreviewState& state_;
  const Compositor& compositor_;
  JsonFile& memory_;
  QHash<QByteArrayView, QQuickItem*> viewers_;
  QQuickItem* current_ = nullptr;
  KeyGroup keys_ = KeyGroup::kDocument;
  QHash<int, Action> pressed_;  // by key code
  QSize offered_;               // the size it was opened with, until someone changes it
  bool awaitsFirstFrame_ = false;
  bool awaitsContent_ = false;
};

}  // namespace peek
