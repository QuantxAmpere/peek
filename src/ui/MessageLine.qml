import QtQuick
import Peek.Shell
import Peek.Theme

// One line at the bottom that says something for a few seconds.
Rectangle {
  id: root

  anchors.bottom: parent.bottom
  anchors.bottomMargin: 16
  anchors.horizontalCenter: parent.horizontalCenter
  border.color: Theme.line
  color: Theme.surface
  height: 36
  opacity: hide.running ? 1 : 0
  radius: 6
  visible: opacity > 0
  width: Math.min(label.implicitWidth + 32, parent.width - 32)

  Behavior on opacity {
    // Not an Animator: those do not run for items that are still invisible.
    NumberAnimation {
      duration: Motion.normal
    }
  }

  Label {
    id: label

    anchors.centerIn: parent
    horizontalAlignment: Text.AlignHCenter
    width: parent.width - 32
  }
  Timer {
    id: hide

    interval: 4000
  }
  Connections {
    function onContentChanged() {
      hide.stop();
    }
    function onMessage(text: string) {
      label.text = text;
      hide.restart();
    }

    target: Preview
  }
}
