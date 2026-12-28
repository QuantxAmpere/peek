import QtQuick
import Peek.Theme

// A button with an icon. Its tooltip says what it does and which key does the same.
Item {
  id: root

  property bool active: false
  property bool below: true
  required property string icon
  property string key: ""
  required property string label

  signal clicked

  Accessible.name: label
  Accessible.role: Accessible.Button
  height: 32
  width: 32

  Rectangle {
    anchors.fill: parent
    color: Theme.text
    opacity: tap.pressed ? 0.18 : hover.hovered ? 0.1 : 0
    radius: 6

    Behavior on opacity {
      OpacityAnimator {
        duration: Motion.quick
      }
    }
  }
  Icon {
    anchors.centerIn: parent
    color: root.active ? Theme.link : hover.hovered ? Theme.text : Theme.textDim
    name: root.icon
    opacity: root.enabled ? 1 : 0.35
  }
  HoverHandler {
    id: hover
  }
  TapHandler {
    id: tap

    gesturePolicy: TapHandler.ReleaseWithinBounds

    onTapped: root.clicked()
  }
  ToolTip {
    below: root.below
    key: root.key
    pressed: tap.pressed
    shown: hover.hovered
    text: root.label
  }
}
