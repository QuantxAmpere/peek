import QtQuick
import Peek.Theme

// Shows which control has the keyboard.
Rectangle {
  required property Item control

  anchors.fill: control
  anchors.margins: -3
  border.color: Theme.accent
  border.width: 2
  color: "transparent"
  radius: 8
  visible: control.activeFocus
}
