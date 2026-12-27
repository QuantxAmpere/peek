import QtQuick
import Peek.Blocks

// Moves its children up and down with the shared scrolling physics.
Item {
  id: root

  property real contentHeight: 0
  default property alias items: content.data
  readonly property alias scroller: scroller

  function act(name: string, pressed: bool, held: bool) {
    switch (name) {
    case "up":
    case "down":
      if (!held)
        scroller.hold(!pressed ? 0 : name === "up" ? -1 : 1);
      return;
    }
    if (!pressed)
      return;
    switch (name) {
    case "pageUp":
      scroller.scrollViews(-0.9);
      break;
    case "pageDown":
      scroller.scrollViews(0.9);
      break;
    case "halfPageUp":
      scroller.scrollViews(-0.5);
      break;
    case "halfPageDown":
      scroller.scrollViews(0.5);
      break;
    case "start":
      scroller.toStart();
      break;
    case "end":
      scroller.toEnd();
      break;
    }
  }

  Scroller {
    id: scroller

    content: root.contentHeight
    item: root
    view: root.height
  }
  Item {
    id: content

    height: root.contentHeight
    width: root.width
    // Whole pixels, so that text stays sharp.
    y: -Math.round(scroller.position * Screen.devicePixelRatio) / Screen.devicePixelRatio
  }
  MouseArea {
    acceptedButtons: Qt.NoButton
    anchors.fill: parent

    onWheel: event => scroller.wheel(event.angleDelta.y, event.pixelDelta.y, event.phase)
  }
  ScrollBar {
    scroller: scroller
  }
}
