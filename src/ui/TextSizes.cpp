#include "ui/TextSizes.hpp"

namespace peek {
namespace {

TextSizes*& instanceSlot() {
  static TextSizes* instance = nullptr;
  return instance;
}

}  // namespace

TextSizes::TextSizes(Settings& settings, JsonFile& memory)
    : text_(TextSize::Kind::kText, settings, memory), binary_(TextSize::Kind::kBinary, settings, memory) {
  // They are members and have no parent, so QML must not think that they are its own.
  QJSEngine::setObjectOwnership(&text_, QJSEngine::CppOwnership);
  QJSEngine::setObjectOwnership(&binary_, QJSEngine::CppOwnership);
}

TextSizes* TextSizes::create(QQmlEngine* /*engine*/, QJSEngine* /*scriptEngine*/) {
  QJSEngine::setObjectOwnership(instanceSlot(), QJSEngine::CppOwnership);
  return instanceSlot();
}

void TextSizes::setInstance(TextSizes* instance) {
  instanceSlot() = instance;
}

void TextSizes::nextFile() {
  text_.nextFile();
  binary_.nextFile();
}

}  // namespace peek
