import QtQuick
import Peek.Theme

// On or off. Return, Space and the arrow keys change it.
Item {
  id: root

  required property bool checked

  signal toggled(bool checked)

  Accessible.checkable: true
  Accessible.checked: checked
  Accessible.role: Accessible.CheckBox
  activeFocusOnTab: enabled
  height: 24
  width: 44

  Keys.onPressed: event => {
    const wanted = event.key === Qt.Key_Left ? false : event.key === Qt.Key_Right ? true : !root.checked;
    if (![Qt.Key_Left, Qt.Key_Right, Qt.Key_Return, Qt.Key_Enter, Qt.Key_Space].includes(event.key))
      return;
    event.accepted = true;
    if (wanted !== root.checked)
      root.toggled(wanted);
  }

  Rectangle {
    anchors.fill: parent
    border.color: root.checked ? Theme.accent : Theme.textDim
    color: root.checked ? Theme.accent : "transparent"
    radius: height / 2

    Rectangle {
      anchors.verticalCenter: parent.verticalCenter
      color: root.checked ? Theme.onAccent : Theme.textDim
      height: 16
      radius: 8
      width: 16
      x: root.checked ? parent.width - width - 4 : 4

      Behavior on x {
        NumberAnimation {
          duration: Motion.quick
          easing: Motion.curve
        }
      }
    }
  }
  FocusRing {
    control: root
  }
  TapHandler {
    onTapped: {
      root.forceActiveFocus();
      root.toggled(!root.checked);
    }
  }
}
