#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QMatrix4x4>
#include <QObject>
#include <QPointF>
#include <QQuickItem>
#include <QSizeF>
#include <QVector3D>

#include "blocks/FrameClock.hpp"
#include "mesh/Bounds.hpp"

namespace peek {

// Looks at a model from all sides. It turns like a turntable: Z is always up. Lengths of the view are pixels,
// as the mouse counts them.
class OrbitCamera : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QQuickItem* item READ item WRITE setItem NOTIFY itemChanged)  // whose frames drive it
  Q_PROPERTY(QSizeF view READ view WRITE setView NOTIFY viewChanged)
  Q_PROPERTY(bool animated MEMBER isAnimated_ NOTIFY viewChanged)
  Q_PROPERTY(double yaw READ yaw NOTIFY changed)
  Q_PROPERTY(double pitch READ pitch NOTIFY changed)
  Q_PROPERTY(double zoom READ zoom NOTIFY changed)  // 1: all of it fits into the view
  Q_PROPERTY(bool fits READ fits NOTIFY changed)

 public:
  static constexpr double kFieldOfView = 35;  // degrees, from top to bottom
  static constexpr double kFirstYaw = -58;
  static constexpr double kFirstPitch = 26;

  explicit OrbitCamera(QObject* parent = nullptr);

  QQuickItem* item() const { return clock_.item(); }

  void setItem(QQuickItem* item);

  QSizeF view() const { return view_; }

  void setView(QSizeF size);

  const Bounds& bounds() const { return bounds_; }

  // Another model starts from the beginning.
  void setBounds(const Bounds& bounds);

  // The same model turned out to be a little larger or smaller. If all of it was in the view, it stays that
  // way.
  void adjustBounds(const Bounds& bounds);

  // How far from the model there may be something else to see.
  void setSurroundings(double distance) { surroundings_ = distance; }

  double yaw() const { return yaw_; }

  double pitch() const { return pitch_; }

  double distance() const { return distance_; }

  double zoom() const { return fitDistance() / distance_; }

  bool fits() const { return fits_; }

  QVector3D target() const { return target_; }

  Q_INVOKABLE QVector3D eye() const;
  // From the eye through a place in the view.
  Q_INVOKABLE QVector3D rayAt(QPointF at) const;

  // How large a pixel is at a distance of one length of rayAt().
  Q_INVOKABLE double pixel() const { return unitsPerPixel(1); }

  QVector3D right() const;
  QVector3D up() const;
  // From the space of the model to what OpenGL draws.
  QMatrix4x4 matrix() const;

  Q_INVOKABLE void turnBy(QPointF distance);
  Q_INVOKABLE void letGo(QPointF velocity);  // pixels per second
  Q_INVOKABLE void panBy(QPointF distance);
  // `at` is a place in the view, which stays where it is.
  Q_INVOKABLE void zoomBy(double factor, QPointF at);
  Q_INVOKABLE void fit();
  Q_INVOKABLE void reset();  // as in the beginning, but on the way there
  // A key that is held: where to turn, -1 to 1 in both directions.
  Q_INVOKABLE void hold(int x, int y);

  void advance(double seconds);

 Q_SIGNALS:
  void itemChanged();
  void viewChanged();
  void changed();

 private:
  void wake();
  void limit();
  void applyDistance(double distance);
  double fitDistance() const;
  double fitDistance(double yaw, double pitch) const;
  double unitsPerPixel(double distance) const;

  FrameClock clock_;
  Bounds bounds_;
  double surroundings_ = 0;
  QSizeF view_;
  bool isAnimated_ = true;

  double yaw_ = kFirstYaw;  // degrees
  double pitch_ = kFirstPitch;
  double yawTarget_ = kFirstYaw;
  double pitchTarget_ = kFirstPitch;
  double distance_ = 1;
  double distanceTarget_ = 1;
  QPointF anchor_;  // in the view, from its middle
  QVector3D target_;
  bool fits_ = true;          // follows the size of the view
  bool isReturning_ = false;  // the target moves to the middle of the model, and the angles to theirs
  QPointF velocity_;          // degrees per second
  QPointF holding_;
};

}  // namespace peek
