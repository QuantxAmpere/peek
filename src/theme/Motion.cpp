#include "theme/Motion.hpp"

namespace peek {
namespace {

Motion*& instanceSlot() {
  static Motion* instance = nullptr;
  return instance;
}

}  // namespace

Motion* Motion::create(QQmlEngine* /*engine*/, QJSEngine* /*scriptEngine*/) {
  QJSEngine::setObjectOwnership(instanceSlot(), QJSEngine::CppOwnership);
  return instanceSlot();
}

void Motion::setInstance(Motion* instance) {
  instanceSlot() = instance;
}

void Motion::setEnabled(bool enabled) {
  if (enabled_ == enabled) return;
  enabled_ = enabled;
  Q_EMIT changed();
}

}  // namespace peek
