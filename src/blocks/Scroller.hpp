#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <QPointF>
#include <QQuickItem>
#include <algorithm>
#include <cstdint>

#include "blocks/FrameClock.hpp"

namespace peek {

// The physics of everything that scrolls, along one axis: wheel, touchpad, held keys and pages.
class Scroller : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QQuickItem* item READ item WRITE setItem NOTIFY itemChanged)  // whose frames drive it
  Q_PROPERTY(double position READ position WRITE jumpTo NOTIFY positionChanged)
  Q_PROPERTY(double content READ content WRITE setContent NOTIFY contentChanged)
  Q_PROPERTY(double view READ view WRITE setView NOTIFY viewChanged)
  Q_PROPERTY(double limit READ limit NOTIFY limitChanged)
  Q_PROPERTY(bool moving READ isMoving NOTIFY movingChanged)

 public:
  explicit Scroller(QObject* parent = nullptr);

  QQuickItem* item() const { return clock_.item(); }

  void setItem(QQuickItem* item);

  double position() const { return position_; }

  double content() const { return content_; }

  void setContent(double length);

  double view() const { return view_; }

  void setView(double length);

  double limit() const { return std::max(0.0, content_ - view_); }

  bool isMoving() const { return mode_ != Mode::kStill; }

  Q_INVOKABLE void jumpTo(double position);
  Q_INVOKABLE void glideTo(double position);
  // Positive goes up, as in QWheelEvent. `pixels` is not zero for touchpads only.
  Q_INVOKABLE void wheel(double angle, double pixels, Qt::ScrollPhase phase);
  // A key that is held: -1 up, 1 down, 0 let go.
  Q_INVOKABLE void hold(int direction);
  Q_INVOKABLE void scrollViews(double count);  // 0.9 is a page
  Q_INVOKABLE void fling(double velocity);     // pixels per second
  // A key; see Viewer.qml. False if it does not scroll.
  Q_INVOKABLE bool act(const QString& name, bool pressed, bool held);

  Q_INVOKABLE void toStart() { goFar(0); }

  Q_INVOKABLE void toEnd() { goFar(limit()); }

  // The same content in another size: every place moves to `place * factor + shift`. Motion goes on.
  Q_INVOKABLE void transform(double factor, double shift, double content);

  // One frame. Called by the window's clock.
  void advance(double seconds);

 Q_SIGNALS:
  void itemChanged();
  void positionChanged();
  void contentChanged();
  void viewChanged();
  void limitChanged();
  void movingChanged();

 private:
  enum class Mode : std::uint8_t {
    kStill,
    kApproach,  // toward target_
    kFollow,    // fingers on the touchpad
    kGlide,     // on with the last velocity after lifting them
    kHold,      // a key is down, or was until a moment ago
  };

  void setMode(Mode mode);
  void setPosition(double position);
  void goFar(double position);

  FrameClock clock_;
  double position_ = 0;
  double content_ = 0;
  double view_ = 0;
  Mode mode_ = Mode::kStill;
  double target_ = 0;
  double velocity_ = 0;     // pixels per second
  double fingerMoved_ = 0;  // since the last frame
  int holding_ = 0;
  double holdStart_ = 0;
};

}  // namespace peek
