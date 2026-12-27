import QtQuick
import Peek.Theme

// Appears next to its parent after the pointer has rested on it for a moment. Stays inside the window.
Rectangle {
  id: root

  property bool below: true
  required property string key
  required property bool shown
  required property string text

  border.color: Theme.line
  color: Theme.surface
  height: 28
  opacity: shown ? 1 : 0
  radius: 6
  visible: opacity > 0
  width: row.width + 20
  x: {
    const centered = (parent.width - width) / 2;
    const left = parent.mapToItem(null, 0, 0).x;
    return Math.max(8 - left, Math.min(centered, (Window.width - 8) - left - width));
  }
  y: below ? parent.height + 6 : -height - 6
  z: 100

  Behavior on opacity {
    SequentialAnimation {
      PauseAnimation {
        duration: root.shown ? 400 : 0
      }
      NumberAnimation {
        duration: Motion.quick
      }
    }
  }

  Row {
    id: row

    anchors.centerIn: parent
    spacing: 8

    Label {
      text: root.text
    }
    Label {
      color: Theme.textDim
      text: root.key
      visible: text !== ""
    }
  }
}
