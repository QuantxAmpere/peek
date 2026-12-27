#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <QPointF>
#include <QQuickItem>
#include <QSizeF>

#include "blocks/FrameClock.hpp"

namespace peek {

// The physics of looking at one flat thing: zoom at a point, pan, and turn. All lengths are pixels of the
// screen, and zoom 1 shows one pixel of the content as one of them.
class ZoomPan : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QQuickItem* item READ item WRITE setItem NOTIFY itemChanged)  // whose frames drive it
  Q_PROPERTY(QSizeF content READ content WRITE setContent NOTIFY contentChanged)
  Q_PROPERTY(QSizeF view READ view WRITE setView NOTIFY viewChanged)
  Q_PROPERTY(double largestFit READ largestFit WRITE setLargestFit NOTIFY contentChanged)
  Q_PROPERTY(bool animated MEMBER isAnimated_ NOTIFY viewChanged)
  // How content starts: turned clockwise by so many quarters.
  Q_PROPERTY(int startQuarters MEMBER startQuarters_ NOTIFY startChanged)
  Q_PROPERTY(double zoom READ zoom NOTIFY changed)
  Q_PROPERTY(QPointF center READ center NOTIFY changed)
  Q_PROPERTY(double angle READ angle NOTIFY changed)
  Q_PROPERTY(bool fits READ fits NOTIFY changed)
  Q_PROPERTY(bool canPan READ canPan NOTIFY changed)

 public:
  static constexpr double kSmallest = 0.05;
  static constexpr double kLargest = 64;  // or that much more than what fits, for small drawings

  explicit ZoomPan(QObject* parent = nullptr);

  QQuickItem* item() const { return clock_.item(); }

  void setItem(QQuickItem* item);

  QSizeF content() const { return content_; }

  // Another content starts from the beginning: all of it in the window.
  void setContent(QSizeF size);

  QSizeF view() const { return view_; }

  void setView(QSizeF size);

  double largestFit() const { return largestFit_; }  // the zoom that fitting never exceeds

  void setLargestFit(double zoom);

  double zoom() const { return zoom_; }

  QPointF center() const { return center_; }  // the place of the content in the middle of the view

  double angle() const { return angle_; }

  bool fits() const { return fits_; }

  bool canPan() const;

  // The zoom at which all of it is seen.
  double fitZoom() const;

  // `at` is a place in the view, which stays where it is.
  Q_INVOKABLE void zoomBy(double factor, QPointF at);
  Q_INVOKABLE void zoomTo(double zoom, QPointF at);
  Q_INVOKABLE void fit();
  Q_INVOKABLE void toggleFit(QPointF at);  // or 100 %
  Q_INVOKABLE void turn(int quarters);     // positive is clockwise
  Q_INVOKABLE void reset();

  Q_INVOKABLE void dragBy(QPointF distance);
  Q_INVOKABLE void letGo(QPointF velocity);  // pixels per second
  // A key that is held: where to look, -1 to 1 in both directions.
  Q_INVOKABLE void hold(int x, int y);

  void advance(double seconds);

 Q_SIGNALS:
  void itemChanged();
  void contentChanged();
  void viewChanged();
  void startChanged();
  void changed();

 private:
  void wake();
  void panBy(QPointF distance);
  void applyZoom(double zoom);
  void keepInside();
  QSizeF turnedContent(double angle) const;
  double fitZoomAt(double angle) const;

  FrameClock clock_;
  QSizeF content_;
  QSizeF view_;
  double largestFit_ = 1;
  bool isAnimated_ = true;
  int startQuarters_ = 0;

  double zoom_ = 1;
  double zoomTarget_ = 1;
  QPointF anchor_;  // in the view, from its middle
  QPointF center_;
  double angle_ = 0;
  double angleTarget_ = 0;
  bool fits_ = true;
  QPointF velocity_;
  QPointF holding_;
};

}  // namespace peek
