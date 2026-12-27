#include "shell/PreviewState.hpp"

namespace peek {
namespace {

PreviewState*& instanceSlot() {
  static PreviewState* instance = nullptr;
  return instance;
}

}  // namespace

PreviewState* PreviewState::create(QQmlEngine* /*engine*/, QJSEngine* /*scriptEngine*/) {
  QJSEngine::setObjectOwnership(instanceSlot(), QJSEngine::CppOwnership);
  return instanceSlot();
}

void PreviewState::setInstance(PreviewState* instance) {
  instanceSlot() = instance;
}

void PreviewState::setContent(Document* document, const QString& name, const QString& position,
                              const QString& side) {
  document_ = document;
  name_ = name;
  position_ = position;
  side_ = side;
  Q_EMIT contentChanged();
  if (const QString text = std::exchange(next_, {}); !text.isEmpty()) Q_EMIT message(text);
}

void PreviewState::setOpen(bool open) {
  if (open_ == open) return;
  open_ = open;
  Q_EMIT openChanged();
}

void PreviewState::setSettingsOpen(bool open) {
  if (settingsOpen_ == open) return;
  settingsOpen_ = open;
  Q_EMIT settingsOpenChanged();
}

}  // namespace peek
