import QtQuick
import Peek.Theme

// A button with words on it. Return and Space press it.
Item {
  id: root

  property string key: ""
  required property string label
  // The one that is most likely wanted.
  property bool primary: false

  signal clicked

  Accessible.name: label
  Accessible.role: Accessible.Button
  activeFocusOnTab: enabled
  height: 32
  opacity: enabled ? 1 : 0.4
  width: name.implicitWidth + 28

  Keys.onPressed: event => {
    if (![Qt.Key_Return, Qt.Key_Enter, Qt.Key_Space].includes(event.key))
      return;
    event.accepted = true;
    if (!event.isAutoRepeat)
      root.clicked();
  }

  Rectangle {
    anchors.fill: parent
    border.color: root.primary ? Theme.accent : Theme.line
    color: root.primary ? Theme.accent : Theme.background
    radius: 6
  }
  Rectangle {
    anchors.fill: parent
    color: root.primary ? Theme.onAccent : Theme.text
    opacity: tap.pressed ? 0.18 : hover.hovered ? 0.1 : 0
    radius: 6
  }
  Label {
    id: name

    anchors.centerIn: parent
    color: root.primary ? Theme.onAccent : Theme.text
    text: root.label
  }
  FocusRing {
    control: root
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
    below: false
    key: root.key
    pressed: tap.pressed
    shown: hover.hovered && root.key !== ""
    text: root.label
  }
}
