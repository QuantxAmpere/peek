import QtQuick
import Peek.Theme
import Peek.Ui

// Says that LibreOffice is at work, and that what is seen until then is not the real thing.
Rectangle {
  id: root

  property alias text: label.text
  property bool waiting: false

  border.color: Theme.line
  color: Theme.surface
  height: 32
  opacity: waiting ? 1 : 0
  radius: 6
  visible: opacity > 0
  width: label.implicitWidth + 40

  Behavior on opacity {
    NumberAnimation {
      duration: Motion.normal
    }
  }

  Rectangle {
    id: dot

    anchors.verticalCenter: parent.verticalCenter
    color: Theme.accent
    height: 8
    radius: 4
    width: 8
    x: 12

    SequentialAnimation {
      loops: Animation.Infinite
      running: root.waiting && Motion.enabled

      OpacityAnimator {
        duration: 700
        target: dot
        to: 0.2
      }
      OpacityAnimator {
        duration: 700
        target: dot
        to: 1
      }
    }
  }
  Label {
    id: label

    anchors.verticalCenter: parent.verticalCenter
    x: 28
  }
}
