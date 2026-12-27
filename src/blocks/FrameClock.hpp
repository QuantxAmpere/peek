#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>

namespace peek {

// Calls tick() once per frame of an item's window while it runs, right before the frame is drawn.
class FrameClock : public QObject {
  Q_OBJECT

 public:
  using QObject::QObject;

  void setItem(QQuickItem* item);

  QQuickItem* item() const { return item_; }

  void start();
  void stop();

  bool isRunning() const { return running_; }

 Q_SIGNALS:
  void tick(double seconds);  // since the last one

 private:
  void setWindow(QQuickWindow* window);
  void frame();

  QPointer<QQuickItem> item_;
  QPointer<QQuickWindow> window_;
  QElapsedTimer sinceLast_;
  bool running_ = false;
};

}  // namespace peek
