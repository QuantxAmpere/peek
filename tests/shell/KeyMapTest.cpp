#include "shell/KeyMap.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

std::optional<Action> press(int key, const QString& text, Qt::KeyboardModifiers modifiers = {},
                            KeyGroup group = KeyGroup::kDocument) {
  return KeyMap::find(group, QKeyEvent(QEvent::KeyPress, key, modifiers, text));
}

}  // namespace

TEST_CASE("No key means two things") {
  const auto bindings = KeyMap::bindings();
  for (std::size_t i = 0; i < bindings.size(); ++i) {
    for (std::size_t j = i + 1; j < bindings.size(); ++j) {
      const auto& a = bindings[i];
      const auto& b = bindings[j];
      const bool sameKey = a.character == b.character && a.key == b.key && a.modifiers == b.modifiers;
      // A viewer may have a key instead of the one for everywhere, if its own comes first.
      const bool together = (!a.group && b.group) || a.group == b.group;
      CAPTURE(i, j);
      CHECK_FALSE((sameKey && together));
    }
  }
}

TEST_CASE("Letters count by what they type") {
  CHECK(press(Qt::Key_U, u"u"_s) == Action::kPreviousColumn);
  CHECK(press(Qt::Key_U, u"\x15"_s, Qt::ControlModifier) == Action::kHalfPageUp);
  CHECK(press(Qt::Key_Plus, u"+"_s, Qt::ShiftModifier) == Action::kZoomIn);
  CHECK(press(Qt::Key_G, u"G"_s, Qt::ShiftModifier) == Action::kEnd);
  CHECK(press(Qt::Key_Escape, u"\x1b"_s) == Action::kClose);
  CHECK(press(Qt::Key_Tab, u"\t"_s) == Action::kSwitchSide);
  CHECK_FALSE(press(Qt::Key_Space, u" "_s, Qt::AltModifier));
}

TEST_CASE("Viewers have their own keys") {
  CHECK(press(Qt::Key_R, u"r"_s, {}, KeyGroup::kImage) == Action::kRotateRight);
  CHECK(press(Qt::Key_R, u"R"_s, Qt::ShiftModifier, KeyGroup::kImage) == Action::kRotateLeft);
  CHECK_FALSE(press(Qt::Key_R, u"r"_s));
  CHECK(press(Qt::Key_E, u"e"_s, {}, KeyGroup::kImage) == Action::kEdit);
  CHECK(press(Qt::Key_S, u"\x13"_s, Qt::ControlModifier, KeyGroup::kImage) == Action::kSave);
  CHECK(press(Qt::Key_S, u"\x13"_s, Qt::ControlModifier | Qt::ShiftModifier, KeyGroup::kImage) ==
        Action::kSaveAs);
  CHECK(press(Qt::Key_W, u"w"_s) == Action::kWrap);
  CHECK(press(Qt::Key_Tab, u"\t"_s, {}, KeyGroup::kSheet) == Action::kNextSheet);
  CHECK(press(Qt::Key_Backtab, {}, Qt::ShiftModifier, KeyGroup::kSheet) == Action::kPreviousSheet);
}
