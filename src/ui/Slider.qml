import QtQuick
import Peek.Theme

// A number between two others. Drag it, turn the wheel, or click twice for its usual value.
Item {
  id: root

  property real from: 0
  readonly property real part: to > from ? Math.max(0, Math.min(1, (value - from) / (to - from))) : 0
  property real to: 1
  property real usual: from
  property real value: 0

  signal moved(value: real)

  Accessible.role: Accessible.Slider
  height: 24

  Rectangle {
    anchors.verticalCenter: parent.verticalCenter
    color: Theme.text
    height: 4
    opacity: 0.2
    radius: 2
    width: parent.width
  }
  Rectangle {
    anchors.verticalCenter: parent.verticalCenter
    color: Theme.accent
    height: 4
    radius: 2
    width: root.width * root.part
  }
  Rectangle {
    anchors.verticalCenter: parent.verticalCenter
    color: Theme.accent
    height: 14
    radius: 7
    width: 14
    x: root.width * root.part - 7
  }
  MouseArea {
    function follow() {
      root.moved(root.from + Math.max(0, Math.min(1, mouseX / width)) * (root.to - root.from));
    }

    anchors.fill: parent
    preventStealing: true

    onDoubleClicked: root.moved(root.usual)
    onPositionChanged: follow()
    onPressed: follow()
    onWheel: event => root.moved(Math.max(root.from, Math.min(root.to, root.value + event.angleDelta.y / 120 * (
                                                                root.to - root.from) / 50)))
  }
}
