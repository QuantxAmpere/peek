#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QColor>
#include <QFileSystemWatcher>
#include <QFont>
#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantAnimation>

#include "core/JobPool.hpp"
#include "theme/Palette.hpp"

namespace peek {

// The colors and fonts of the desktop, also while they change. `Theme` in QML.
class Theme : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(QColor background READ background NOTIFY changed)
  Q_PROPERTY(QColor surface READ surface NOTIFY changed)
  Q_PROPERTY(QColor text READ text NOTIFY changed)
  Q_PROPERTY(QColor textDim READ textDim NOTIFY changed)
  Q_PROPERTY(QColor accent READ accent NOTIFY changed)
  Q_PROPERTY(QColor link READ link NOTIFY changed)
  Q_PROPERTY(QColor onAccent READ onAccent NOTIFY changed)
  Q_PROPERTY(QColor line READ line NOTIFY changed)
  Q_PROPERTY(QColor error READ error NOTIFY changed)
  Q_PROPERTY(QColor warning READ warning NOTIFY changed)
  Q_PROPERTY(QColor success READ success NOTIFY changed)
  Q_PROPERTY(QColor codeBackground READ codeBackground NOTIFY changed)
  Q_PROPERTY(QColor codeText READ codeText NOTIFY changed)
  // Not a function with an index: what QML gets from one does not follow a change of the theme.
  Q_PROPERTY(QList<QColor> code READ code NOTIFY changed)
  Q_PROPERTY(QFont fontUi READ fontUi NOTIFY fontsChanged)
  Q_PROPERTY(QFont fontMono READ fontMono NOTIFY fontsChanged)

 public:
  explicit Theme(JobPool& jobs, QObject* parent = nullptr);

  static Theme* create(QQmlEngine* engine, QJSEngine* scriptEngine);
  static void setInstance(Theme* instance);
  // Null in tests that do not need one.
  static Theme* instance();

  const Palette& palette() const { return shown_; }

  QColor background() const { return shown_.background; }

  QColor surface() const { return shown_.surface; }

  QColor text() const { return shown_.text; }

  QColor textDim() const { return shown_.textDim; }

  QColor accent() const { return shown_.accent; }

  QColor link() const { return shown_.link; }

  QColor onAccent() const { return shown_.onAccent; }

  QColor line() const { return shown_.line; }

  QColor error() const { return shown_.error; }

  QColor warning() const { return shown_.warning; }

  QColor success() const { return shown_.success; }

  QColor codeBackground() const { return shown_.codeBackground; }

  QColor codeText() const { return shown_.codeText; }

  QList<QColor> code() const { return {shown_.code.begin(), shown_.code.end()}; }

  QFont fontUi() const { return fontUi_; }

  QFont fontMono() const { return fontMono_; }

  // How long a change takes to fade in, in milliseconds.
  void setFadeDuration(int milliseconds) { fade_.setDuration(milliseconds); }

  bool eventFilter(QObject* watched, QEvent* event) override;

 Q_SIGNALS:
  void changed();
  void fontsChanged();

 private:
  struct Files {
    std::optional<KittyColors> kitty;
    std::optional<SchemeColors> scheme;
  };

  static Files readThemeFiles();
  void watchFiles();
  void update(bool fade);
  void readFiles();

  JobPool& jobs_;
  Job reading_;
  QFileSystemWatcher watcher_;
  QTimer settleTimer_;  // themes change file by file and signal by signal
  Files files_;
  Palette from_;
  Palette to_;
  Palette shown_;
  QVariantAnimation fade_;
  QFont fontUi_;
  QFont fontMono_;
};

}  // namespace peek
