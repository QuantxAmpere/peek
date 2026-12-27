#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QQmlEngine>

#include "core/Settings.hpp"

namespace peek {

// Makes the settings available in QML as `Settings`; core itself knows nothing about QML.
struct SettingsSingleton {
  Q_GADGET
  QML_FOREIGN(peek::Settings)
  QML_NAMED_ELEMENT(Settings)
  QML_SINGLETON

 public:
  static Settings* create(QQmlEngine* engine, QJSEngine* scriptEngine);
  static void setInstance(Settings* instance);
};

}  // namespace peek
