import QtQuick
import Peek.Theme

// The buttons of a viewer. Floats at the bottom, appears when the mouse moves, and leaves when it rests.
Rectangle {
  id: root

  default property alias items: row.data
  property bool shown: false

  function wake() {
    shown = true;
    rest.restart();
  }

  anchors.bottom: parent.bottom
  anchors.bottomMargin: 16
  anchors.horizontalCenter: parent.horizontalCenter
  border.color: Theme.line
  color: Theme.surface
  height: 40
  opacity: shown || hover.hovered ? 1 : 0
  radius: 6
  visible: opacity > 0
  width: row.width + 8

  Behavior on opacity {
    NumberAnimation {
      duration: Motion.normal
      easing: Motion.curve
    }
  }

  Row {
    id: row

    height: 32
    x: 4
    y: 4
  }
  HoverHandler {
    id: hover
  }
  // Clicks between the buttons are not meant for the content.
  TapHandler {
  }
  Timer {
    id: rest

    interval: 1500

    onTriggered: root.shown = false
  }
}
