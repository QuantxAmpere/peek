#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QPointer>
#include <QQuickRhiItem>

#include "scene/OrbitCamera.hpp"
#include "scene/Scene.hpp"

namespace peek {

// What all 3D views have in common: a camera, the colors of the theme, and the ground.
class SceneItem : public QQuickRhiItem {
  Q_OBJECT
  QML_ANONYMOUS
  Q_PROPERTY(peek::OrbitCamera* camera READ camera WRITE setCamera NOTIFY cameraChanged)
  Q_PROPERTY(QColor background READ background WRITE setBackground NOTIFY colorsChanged)
  Q_PROPERTY(QColor text READ text WRITE setText NOTIFY colorsChanged)
  Q_PROPERTY(QColor accent READ accent WRITE setAccent NOTIFY colorsChanged)
  Q_PROPERTY(QColor line READ line WRITE setLine NOTIFY colorsChanged)
  Q_PROPERTY(double ground READ ground WRITE setGround NOTIFY groundChanged)  // its opacity
  Q_PROPERTY(double sweep READ sweep WRITE setSweep NOTIFY groundChanged)

 public:
  explicit SceneItem(QQuickItem* parent = nullptr);

  OrbitCamera* camera() const { return camera_; }

  void setCamera(OrbitCamera* camera);

  QColor background() const { return state_.background; }

  void setBackground(const QColor& color) { setColor(state_.background, color); }

  QColor text() const { return state_.text; }

  void setText(const QColor& color) { setColor(state_.text, color); }

  QColor accent() const { return state_.accent; }

  void setAccent(const QColor& color) { setColor(state_.accent, color); }

  QColor line() const { return state_.line; }

  void setLine(const QColor& color) { setColor(state_.line, color); }

  double ground() const { return static_cast<double>(state_.groundOpacity); }

  void setGround(double opacity);

  double sweep() const { return static_cast<double>(state_.sweep); }

  void setSweep(double sweep);

  // For the renderer, while the GUI thread waits.
  virtual SceneState scene() const;

 Q_SIGNALS:
  void cameraChanged();
  void colorsChanged();
  void groundChanged();

 private:
  void setColor(QColor& color, const QColor& value);

  QPointer<OrbitCamera> camera_;
  SceneState state_;
};

}  // namespace peek
