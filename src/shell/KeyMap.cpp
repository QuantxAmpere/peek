#include "shell/KeyMap.hpp"

#include <algorithm>
#include <array>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;
using Binding = KeyMap::Binding;

constexpr Binding typed(char16_t character, Action action) {
  return {.group = {}, .character = character, .key = 0, .modifiers = {}, .action = action};
}

constexpr Binding pressed(int key, Action action, Qt::KeyboardModifiers modifiers = {}) {
  return {.group = {}, .character = {}, .key = key, .modifiers = modifiers, .action = action};
}

constexpr Binding in(KeyGroup group, Binding binding) {
  binding.group = group;
  return binding;
}

constexpr std::array kBindings = {
    // Before the arrows without Shift, which do not care about it.
    in(KeyGroup::kMedia, pressed(Qt::Key_Up, Action::kLouder, Qt::ShiftModifier)),
    in(KeyGroup::kMedia, pressed(Qt::Key_Down, Action::kQuieter, Qt::ShiftModifier)),
    in(KeyGroup::kModel, pressed(Qt::Key_Left, Action::kPanLeft, Qt::ShiftModifier)),
    in(KeyGroup::kModel, pressed(Qt::Key_Down, Action::kPanDown, Qt::ShiftModifier)),
    in(KeyGroup::kModel, pressed(Qt::Key_Up, Action::kPanUp, Qt::ShiftModifier)),
    in(KeyGroup::kModel, pressed(Qt::Key_Right, Action::kPanRight, Qt::ShiftModifier)),

    // Instead of the switch between text and bytes, which there is none of.
    in(KeyGroup::kSheet, pressed(Qt::Key_Tab, Action::kNextSheet)),
    in(KeyGroup::kSheet, pressed(Qt::Key_Backtab, Action::kPreviousSheet, Qt::ShiftModifier)),
    in(KeyGroup::kSheet, pressed(Qt::Key_PageDown, Action::kNextSheet, Qt::ControlModifier)),
    in(KeyGroup::kSheet, pressed(Qt::Key_PageUp, Action::kPreviousSheet, Qt::ControlModifier)),

    pressed(Qt::Key_Escape, Action::kClose),
    pressed(Qt::Key_Space, Action::kClose),
    pressed(Qt::Key_Return, Action::kOpen),
    pressed(Qt::Key_Enter, Action::kOpen),
    typed(u'u', Action::kPreviousColumn),
    typed(u'i', Action::kNextRow),
    typed(u'o', Action::kPreviousRow),
    typed(u'p', Action::kNextColumn),
    typed(u',', Action::kSettings),
    pressed(Qt::Key_Tab, Action::kSwitchSide),

    typed(u'+', Action::kZoomIn),
    typed(u'=', Action::kZoomIn),  // the same key without Shift on many keyboards
    typed(u'*', Action::kZoomIn),  // and with Shift on German ones
    typed(u'-', Action::kZoomOut),
    typed(u'_', Action::kZoomOut),
    typed(u'0', Action::kZoomReset),
    typed(u'h', Action::kLeft),
    typed(u'j', Action::kDown),
    typed(u'k', Action::kUp),
    typed(u'l', Action::kRight),
    pressed(Qt::Key_Left, Action::kLeft),
    pressed(Qt::Key_Down, Action::kDown),
    pressed(Qt::Key_Up, Action::kUp),
    pressed(Qt::Key_Right, Action::kRight),

    in(KeyGroup::kDocument, pressed(Qt::Key_PageUp, Action::kPageUp)),
    in(KeyGroup::kDocument, pressed(Qt::Key_PageDown, Action::kPageDown)),
    in(KeyGroup::kDocument, pressed(Qt::Key_U, Action::kHalfPageUp, Qt::ControlModifier)),
    in(KeyGroup::kDocument, pressed(Qt::Key_D, Action::kHalfPageDown, Qt::ControlModifier)),
    in(KeyGroup::kDocument, pressed(Qt::Key_Home, Action::kStart)),
    in(KeyGroup::kDocument, pressed(Qt::Key_End, Action::kEnd)),
    in(KeyGroup::kDocument, typed(u'g', Action::kStart)),
    in(KeyGroup::kDocument, typed(u'G', Action::kEnd)),
    in(KeyGroup::kDocument, typed(u's', Action::kSource)),
    in(KeyGroup::kDocument, typed(u'w', Action::kWrap)),

    in(KeyGroup::kImage, typed(u'r', Action::kRotateRight)),
    in(KeyGroup::kImage, typed(u'R', Action::kRotateLeft)),
    in(KeyGroup::kImage, typed(u'e', Action::kEdit)),
    in(KeyGroup::kImage, pressed(Qt::Key_S, Action::kSaveAs, Qt::ControlModifier | Qt::ShiftModifier)),
    in(KeyGroup::kImage, pressed(Qt::Key_S, Action::kSave, Qt::ControlModifier)),

    in(KeyGroup::kMedia, typed(u's', Action::kPlay)),
    in(KeyGroup::kMedia, typed(u'm', Action::kMute)),
    in(KeyGroup::kMedia, typed(u'w', Action::kWaveform)),

    in(KeyGroup::kGcode, typed(u's', Action::kPlay)),
    in(KeyGroup::kGcode, typed(u'c', Action::kColors)),
    in(KeyGroup::kGcode, typed(u't', Action::kTravels)),
    in(KeyGroup::kGcode, typed(u'f', Action::kFit)),
    in(KeyGroup::kGcode, pressed(Qt::Key_PageUp, Action::kPageUp)),
    in(KeyGroup::kGcode, pressed(Qt::Key_PageDown, Action::kPageDown)),
    in(KeyGroup::kGcode, pressed(Qt::Key_Home, Action::kStart)),
    in(KeyGroup::kGcode, pressed(Qt::Key_End, Action::kEnd)),

    in(KeyGroup::kSheet, pressed(Qt::Key_PageUp, Action::kPageUp)),
    in(KeyGroup::kSheet, pressed(Qt::Key_PageDown, Action::kPageDown)),
    in(KeyGroup::kSheet, pressed(Qt::Key_U, Action::kHalfPageUp, Qt::ControlModifier)),
    in(KeyGroup::kSheet, pressed(Qt::Key_D, Action::kHalfPageDown, Qt::ControlModifier)),
    in(KeyGroup::kSheet, pressed(Qt::Key_Home, Action::kStart)),
    in(KeyGroup::kSheet, pressed(Qt::Key_End, Action::kEnd)),
    in(KeyGroup::kSheet, typed(u'g', Action::kStart)),
    in(KeyGroup::kSheet, typed(u'G', Action::kEnd)),

    in(KeyGroup::kModel, typed(u'f', Action::kFit)),
    in(KeyGroup::kModel, typed(u'w', Action::kWireframe)),
    in(KeyGroup::kModel, typed(u'e', Action::kEdges)),
    in(KeyGroup::kModel, typed(u'H', Action::kPanLeft)),
    in(KeyGroup::kModel, typed(u'J', Action::kPanDown)),
    in(KeyGroup::kModel, typed(u'K', Action::kPanUp)),
    in(KeyGroup::kModel, typed(u'L', Action::kPanRight)),
};

bool matches(const Binding& binding, const QKeyEvent& event) {
  // Shift is part of the character, and the keypad is not a different key.
  const Qt::KeyboardModifiers modifiers =
      event.modifiers() &
      (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier | (binding.modifiers & Qt::ShiftModifier));
  if (modifiers != binding.modifiers) return false;
  if (binding.key != 0) return event.key() == binding.key;
  return event.text().size() == 1 && event.text().front() == binding.character;
}

}  // namespace

QString actionName(Action action) {
  switch (action) {
    case Action::kZoomIn:
      return u"zoomIn"_s;
    case Action::kZoomOut:
      return u"zoomOut"_s;
    case Action::kZoomReset:
      return u"zoomReset"_s;
    case Action::kLeft:
      return u"left"_s;
    case Action::kDown:
      return u"down"_s;
    case Action::kUp:
      return u"up"_s;
    case Action::kRight:
      return u"right"_s;
    case Action::kPageUp:
      return u"pageUp"_s;
    case Action::kPageDown:
      return u"pageDown"_s;
    case Action::kHalfPageUp:
      return u"halfPageUp"_s;
    case Action::kHalfPageDown:
      return u"halfPageDown"_s;
    case Action::kStart:
      return u"start"_s;
    case Action::kEnd:
      return u"end"_s;
    case Action::kRotateRight:
      return u"rotateRight"_s;
    case Action::kRotateLeft:
      return u"rotateLeft"_s;
    case Action::kEdit:
      return u"edit"_s;
    case Action::kSave:
      return u"save"_s;
    case Action::kSaveAs:
      return u"saveAs"_s;
    case Action::kSource:
      return u"source"_s;
    case Action::kWrap:
      return u"wrap"_s;
    case Action::kPlay:
      return u"play"_s;
    case Action::kMute:
      return u"mute"_s;
    case Action::kLouder:
      return u"louder"_s;
    case Action::kQuieter:
      return u"quieter"_s;
    case Action::kWaveform:
      return u"waveform"_s;
    case Action::kColors:
      return u"colors"_s;
    case Action::kTravels:
      return u"travels"_s;
    case Action::kFit:
      return u"fit"_s;
    case Action::kWireframe:
      return u"wireframe"_s;
    case Action::kEdges:
      return u"edges"_s;
    case Action::kNextSheet:
      return u"nextSheet"_s;
    case Action::kPreviousSheet:
      return u"previousSheet"_s;
    case Action::kPanLeft:
      return u"panLeft"_s;
    case Action::kPanDown:
      return u"panDown"_s;
    case Action::kPanUp:
      return u"panUp"_s;
    case Action::kPanRight:
      return u"panRight"_s;
    case Action::kClose:
    case Action::kOpen:
    case Action::kPreviousColumn:
    case Action::kNextRow:
    case Action::kPreviousRow:
    case Action::kNextColumn:
    case Action::kSettings:
    case Action::kSwitchSide:
      break;
  }
  return {};
}

std::span<const Binding> KeyMap::bindings() {
  return kBindings;
}

std::optional<Action> KeyMap::find(KeyGroup group, const QKeyEvent& event) {
  const auto* binding = std::ranges::find_if(kBindings, [&](const Binding& each) {
    return (!each.group || each.group == group) && matches(each, event);
  });
  if (binding == kBindings.end()) return std::nullopt;
  return binding->action;
}

}  // namespace peek
