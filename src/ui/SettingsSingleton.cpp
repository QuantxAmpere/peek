#include "ui/SettingsSingleton.hpp"

namespace peek {
namespace {

Settings*& instanceSlot() {
  static Settings* instance = nullptr;
  return instance;
}

}  // namespace

Settings* SettingsSingleton::create(QQmlEngine* /*engine*/, QJSEngine* /*scriptEngine*/) {
  QJSEngine::setObjectOwnership(instanceSlot(), QJSEngine::CppOwnership);
  return instanceSlot();
}

void SettingsSingleton::setInstance(Settings* instance) {
  instanceSlot() = instance;
}

}  // namespace peek
