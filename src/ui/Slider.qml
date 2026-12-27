import QtQuick
import Peek.Theme

// A number between two others. Drag it, turn the wheel, or click twice for its usual value. With the keyboard, the arrow
// keys change it by one step, with Shift by ten.
Item {
  id: root

  property real from: 0
  // Where the colored part begins.
  property real origin: from
  readonly property real originPart: to > from ? (origin - from) / (to - from) : 0
  readonly property real part: to > from ? Math.max(0, Math.min(1, (value - from) / (to - from))) : 0
  property real step: (to - from) / 100
  // Whether the keyboard can get to it.
  property bool takesFocus: false
  property real to: 1
  property real usual: from
  property real value: 0

  signal moved(value: real)

  function moveBy(steps: real) {
    const next = Math.max(from, Math.min(to, value + steps * step));
    if (next !== value)
      moved(next);
  }

  Accessible.role: Accessible.Slider
  activeFocusOnTab: takesFocus
  height: 24

  Keys.onPressed: event => {
    if (!takesFocus || ![Qt.Key_Left, Qt.Key_Right].includes(event.key))
      return;
    event.accepted = true;
    moveBy((event.key === Qt.Key_Left ? -1 : 1) * (event.modifiers & Qt.ShiftModifier ? 10 : 1));
  }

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
    width: root.width * Math.abs(root.part - root.originPart)
    x: root.width * Math.min(root.part, root.originPart)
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
    onPressed: {
      if (root.takesFocus)
        root.forceActiveFocus();
      follow();
    }
    onWheel: event => root.moved(Math.max(root.from, Math.min(root.to, root.value + event.angleDelta.y / 120 * (
                                                                root.to - root.from) / 50)))
  }
  FocusRing {
    control: root
  }
}
