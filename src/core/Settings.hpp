#pragma once

#include <QObject>
#include <QString>

#include "core/JsonFile.hpp"

namespace peek {

// What the user can choose, from settings.json. A missing or broken value counts as the default.
class Settings : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString focusAfterOpen READ focusAfterOpen WRITE setFocusAfterOpen NOTIFY changed)
  // Whether the window of Thunar goes away after opening a file from it, and comes back when the program is
  // closed. The second one is only true together with the first.
  Q_PROPERTY(bool hideThunar READ hideThunar WRITE setHideThunar NOTIFY changed)
  Q_PROPERTY(bool bringThunarBack READ bringThunarBack WRITE setBringThunarBack NOTIFY changed)
  Q_PROPERTY(bool autoplay READ autoplay WRITE setAutoplay NOTIFY changed)
  Q_PROPERTY(bool videoWaveform READ videoWaveform WRITE setVideoWaveform NOTIFY changed)
  Q_PROPERTY(bool wrapLines READ wrapLines WRITE setWrapLines NOTIFY changed)
  Q_PROPERTY(bool animations READ animations WRITE setAnimations NOTIFY changed)
  // How a CAD model builds itself up: "points" (points, edges, faces), or "plane", like all other models.
  Q_PROPERTY(QString stepAnimation READ stepAnimation WRITE setStepAnimation NOTIFY changed)
  Q_PROPERTY(QString terminal READ terminal WRITE setTerminal NOTIFY changed)
  Q_PROPERTY(int textSize READ textSize WRITE setTextSize NOTIFY changed)
  Q_PROPERTY(int binaryTextSize READ binaryTextSize WRITE setBinaryTextSize NOTIFY changed)
  Q_PROPERTY(bool rememberZoom READ rememberZoom WRITE setRememberZoom NOTIFY changed)

 public:
  static constexpr int kSmallestText = 6;  // pixels
  static constexpr int kLargestText = 48;

  Settings(JobPool& jobs, const QString& path, QObject* parent = nullptr);

  QString focusAfterOpen() const;  // "program" or "thunar"
  bool hideThunar() const;
  bool bringThunarBack() const;
  bool autoplay() const;
  bool videoWaveform() const;
  bool wrapLines() const;
  bool animations() const;
  QString stepAnimation() const;
  QString terminal() const;
  int textSize() const;        // of everything that is made of text, in pixels
  int binaryTextSize() const;  // of bytes
  bool rememberZoom() const;   // whether a text size that someone zoomed to stays

  void setFocusAfterOpen(const QString& target);
  void setHideThunar(bool enabled);
  void setBringThunarBack(bool enabled);
  void setAutoplay(bool enabled);
  void setVideoWaveform(bool enabled);
  void setWrapLines(bool enabled);
  void setAnimations(bool enabled);
  void setStepAnimation(const QString& kind);
  void setTerminal(const QString& command);
  void setTextSize(int pixels);
  void setBinaryTextSize(int pixels);
  void setRememberZoom(bool enabled);

 Q_SIGNALS:
  void changed();

 private:
  void set(QLatin1StringView key, const QJsonValue& value);
  int size(QLatin1StringView key) const;

  JsonFile file_;
};

}  // namespace peek
