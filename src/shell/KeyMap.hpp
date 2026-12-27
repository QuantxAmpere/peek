#pragma once

#include <QKeyEvent>
#include <QList>
#include <QString>
#include <cstdint>
#include <optional>
#include <span>

#include "session/ViewerRegistry.hpp"

namespace peek {

enum class Action : std::uint8_t {
  // For the shell
  kClose,
  kOpen,
  kPreviousColumn,
  kNextRow,
  kPreviousRow,
  kNextColumn,
  kSettings,
  kSwitchSide,
  // For the viewer
  kZoomIn,
  kZoomOut,
  kZoomReset,
  kLeft,
  kDown,
  kUp,
  kRight,
  kPageUp,
  kPageDown,
  kHalfPageUp,
  kHalfPageDown,
  kStart,
  kEnd,
  kRotateRight,
  kRotateLeft,
  kEdit,
  kSave,
  kSaveAs,
  kSource,
  kWrap,
  kPlay,
  kMute,
  kLouder,
  kQuieter,
  kWaveform,
  kColors,
  kTravels,
  kFit,
  kWireframe,
  kEdges,
  kPanLeft,
  kPanDown,
  kPanUp,
  kPanRight,
  kNextSheet,
  kPreviousSheet,
};

// What a viewer's QML gets as the name of an action: "zoomIn", "left".
QString actionName(Action action);

// The one table of all keys.
class KeyMap {
 public:
  struct Binding {
    std::optional<KeyGroup> group;  // none: everywhere
    // Letters and signs are matched by the character they type, everything else by its key code.
    QChar character;
    int key = 0;
    Qt::KeyboardModifiers modifiers;
    Action action = Action::kClose;
  };

  static std::span<const Binding> bindings();
  static std::optional<Action> find(KeyGroup group, const QKeyEvent& event);
};

}  // namespace peek
