#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QEasingCurve>
#include <QObject>
#include <QQmlEngine>

namespace peek {

// The only durations and curves of the interface, in milliseconds. `Motion` in QML.
class Motion : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(bool enabled READ isEnabled NOTIFY changed)
  Q_PROPERTY(int quick READ quick NOTIFY changed)
  Q_PROPERTY(int normal READ normal NOTIFY changed)
  Q_PROPERTY(int slow READ slow NOTIFY changed)
  Q_PROPERTY(int reveal READ reveal NOTIFY changed)
  Q_PROPERTY(QEasingCurve curve READ curve CONSTANT)

 public:
  // Without a default: QML would rather create its own than ask create().
  explicit Motion(QObject* parent) : QObject(parent) {}

  static Motion* create(QQmlEngine* engine, QJSEngine* scriptEngine);
  static void setInstance(Motion* instance);

  bool isEnabled() const { return enabled_; }

  void setEnabled(bool enabled);

  int quick() const { return enabled_ ? 90 : 0; }

  int normal() const { return enabled_ ? 160 : 0; }

  int slow() const { return enabled_ ? 260 : 0; }

  int reveal() const { return enabled_ ? 420 : 0; }

  QEasingCurve curve() const { return QEasingCurve::OutCubic; }

 Q_SIGNALS:
  void changed();

 private:
  bool enabled_ = true;
};

}  // namespace peek
