import QtQuick
import Peek.Blocks
import Peek.Theme

// Shows while something moves or the pointer is on it. Thin to look at, 10 pixels wide to grab.
Item {
  id: root

  readonly property real handleLength: Math.min(height, Math.max(32, height * scroller.view / Math.max(1,
                                                                                                       scroller.content)))
  property bool recentlyMoved: false
  required property Scroller scroller
  readonly property real track: height - handleLength

  anchors.bottom: parent.bottom
  anchors.right: parent.right
  anchors.top: parent.top
  opacity: mouse.containsMouse || mouse.pressed || recentlyMoved ? 1 : 0
  visible: scroller.limit > 0
  width: 10

  Behavior on opacity {
    OpacityAnimator {
      duration: Motion.normal
    }
  }

  Connections {
    function onPositionChanged() {
      root.recentlyMoved = true;
      hide.restart();
    }

    target: root.scroller
  }
  Timer {
    id: hide

    interval: 800

    onTriggered: root.recentlyMoved = false
  }
  Rectangle {
    anchors.right: parent.right
    anchors.rightMargin: 2
    color: Theme.text
    height: root.handleLength
    opacity: mouse.pressed ? 0.6 : 0.35
    radius: width / 2
    width: mouse.containsMouse || mouse.pressed ? 6 : 4
    y: root.scroller.limit > 0 ? root.track * root.scroller.position / root.scroller.limit : 0
  }
  MouseArea {
    id: mouse

    property real grabbedAt: 0

    anchors.fill: parent
    hoverEnabled: true

    onPositionChanged: event => {
      if (pressed && root.track > 0)
        root.scroller.jumpTo((event.y - grabbedAt) / root.track * root.scroller.limit);
    }
    onPressed: event => {
      const top = root.scroller.limit > 0 ? root.track * root.scroller.position / root.scroller.limit : 0;
      const onHandle = event.y >= top && event.y <= top + root.handleLength;
      grabbedAt = onHandle ? event.y - top : root.handleLength / 2;
    }
  }
}
