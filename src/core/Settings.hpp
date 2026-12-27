#pragma once

#include <QObject>
#include <QString>

#include "core/JsonFile.hpp"

namespace peek {

// What the user can choose, from settings.json. A missing or broken value counts as the default.
class Settings : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString focusAfterOpen READ focusAfterOpen WRITE setFocusAfterOpen NOTIFY changed)
  Q_PROPERTY(bool autoplay READ autoplay WRITE setAutoplay NOTIFY changed)
  Q_PROPERTY(bool videoWaveform READ videoWaveform WRITE setVideoWaveform NOTIFY changed)
  Q_PROPERTY(bool animations READ animations WRITE setAnimations NOTIFY changed)
  Q_PROPERTY(QString terminal READ terminal WRITE setTerminal NOTIFY changed)

 public:
  Settings(JobPool& jobs, const QString& path, QObject* parent = nullptr);

  QString focusAfterOpen() const;  // "program" or "thunar"
  bool autoplay() const;
  bool videoWaveform() const;
  bool animations() const;
  QString terminal() const;

  void setFocusAfterOpen(const QString& target);
  void setAutoplay(bool enabled);
  void setVideoWaveform(bool enabled);
  void setAnimations(bool enabled);
  void setTerminal(const QString& command);

 Q_SIGNALS:
  void changed();

 private:
  void set(QLatin1StringView key, const QJsonValue& value);

  JsonFile file_;
};

}  // namespace peek
