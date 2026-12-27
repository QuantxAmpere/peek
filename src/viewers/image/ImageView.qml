pragma ComponentBehavior: Bound

import QtQuick
import Peek.Blocks
import Peek.Shell
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Image

// Looks at one image: zoom, pan and turn. The panel on the right edits it.
Viewer {
  id: root

  readonly property ImageEditor editor: image?.editor ?? null
  property int holdX: 0
  property int holdY: 0
  readonly property ImageDocument image: document as ImageDocument
  readonly property point middle: Qt.point(pan.view.width / 2, pan.view.height / 2)
  readonly property real ratio: Screen.devicePixelRatio

  function act(name: string, pressed: bool, held: bool) {
    const directions = {
      "left": [-1, 0],
      "right": [1, 0],
      "up": [0, -1],
      "down": [0, 1]
    };
    if (name in directions) {
      if (held)
        return;
      const [x, y] = directions[name];
      if (x !== 0)
        holdX = pressed ? x : holdX === x ? 0 : holdX;
      if (y !== 0)
        holdY = pressed ? y : holdY === y ? 0 : holdY;
      pan.hold(holdX, holdY);
      return;
    }
    if (!pressed)
      return;
    switch (name) {
    case "zoomIn":
      pan.zoomBy(1.1, middle);
      break;
    case "zoomOut":
      pan.zoomBy(1 / 1.1, middle);
      break;
    case "zoomReset":
      pan.fit();
      break;
    case "rotateRight":
      if (!held)
        turn(1);
      break;
    case "rotateLeft":
      if (!held)
        turn(-1);
      break;
    case "edit":
      if (!held)
        panel.open = !panel.open;
      break;
    case "save":
      if (!held)
        editor?.save();
      break;
    case "saveAs":
      if (!held)
        editor?.saveAs();
      break;
    }
  }

  // Something is there now. A blurred picture that turns into it covers the change, unless one was there before.
  function revealIfReady() {
    if (reveal.done || !document || document.loading)
      return;
    reveal.done = true;
    const now = document as ImageDocument;
    if (document.ready && !now.scalable && !now.editor.unsaved)
      reveal.restart();
  }
  function turn(quarters: int) {
    editor?.turn(quarters);
    pan.startQuarters = editor?.quarters ?? 0;
    pan.turn(quarters);
  }

  scrollX: pan.center.x
  scrollY: pan.center.y
  turned: ((pan.angle % 360) + 360) % 360
  zoom: pan.zoom

  onDocumentChanged: {
    reveal.stop();
    reveal.done = false;
    surface.reveal = 1;
    holdX = 0;
    holdY = 0;
    // Not `editor`: that may still be the one before.
    pan.startQuarters = (document as ImageDocument)?.editor.quarters ?? 0;
    pan.reset();
    revealIfReady();
  }

  Connections {
    function onStageChanged() {
      root.revealIfReady();
    }

    target: root.document
  }
  Connections {
    function onAskingChanged() {
      if (root.editor.asksToOverwrite || root.editor.pathWanted !== "")
        panel.open = true;
    }
    function onFailed(text: string) {
      Preview.message(text);
    }

    target: root.editor
  }
  NumberAnimation {
    id: reveal

    property bool done: false

    duration: Motion.normal
    easing: Motion.curve
    from: 0
    property: "reveal"
    target: surface
    to: 1
  }
  ZoomPan {
    id: pan

    animated: Motion.enabled
    content: root.image?.size ?? Qt.size(0, 0)
    item: root
    // Drawings have no pixels of their own, so they may be as large as the window.
    largestFit: root.image?.scalable ? 64 : 1
    view: Qt.size(stage.width * root.ratio, stage.height * root.ratio)
  }
  Item {
    id: stage

    anchors.bottom: parent.bottom
    anchors.left: parent.left
    anchors.right: panel.left
    anchors.top: parent.top
    clip: true

    TileSurface {
      id: surface

      anchors.fill: parent
      angle: pan.angle
      center: pan.center
      checkerDark: Theme.surface
      checkerLight: Theme.background
      colors: root.editor?.matrix ?? Qt.matrix4x4()
      provider: root.image?.tiles ?? null
      zoom: pan.zoom
    }

    // Where the image is going to be, until all of it is there.
    Item {
      id: frame

      readonly property bool wanted: !(root.document?.ready ?? true) && pan.content.width > 0

      anchors.centerIn: parent
      height: pan.content.height * pan.zoom / root.ratio
      opacity: wanted ? 1 : 0
      visible: opacity > 0
      width: pan.content.width * pan.zoom / root.ratio

      Behavior on opacity {
        enabled: !frame.wanted

        OpacityAnimator {
          duration: Motion.normal
        }
      }

      Rectangle {
        anchors.fill: parent
        border.color: Theme.line
        color: "transparent"
      }
      Repeater {
        model: 4

        Item {
          id: corner

          required property int index

          rotation: index * 90
          x: index === 1 || index === 2 ? frame.width : 0
          y: index >= 2 ? frame.height : 0

          Rectangle {
            color: Theme.accent
            height: 2
            width: 20
          }
          Rectangle {
            color: Theme.accent
            height: 20
            width: 2
          }
        }
      }
    }
    HoverHandler {
      cursorShape: drag.active ? Qt.ClosedHandCursor : pan.canPan ? Qt.OpenHandCursor : Qt.ArrowCursor

      onPointChanged: toolbar.wake()
    }
    DragHandler {
      id: drag

      property point last

      target: null

      onActiveChanged: {
        last = Qt.point(0, 0);
        if (!active)
          pan.letGo(Qt.point(centroid.velocity.x * root.ratio, centroid.velocity.y * root.ratio));
      }
      onActiveTranslationChanged: {
        if (!active)
          return;
        pan.dragBy(Qt.point((activeTranslation.x - last.x) * root.ratio, (activeTranslation.y - last.y)
                            * root.ratio));
        last = Qt.point(activeTranslation.x, activeTranslation.y);
      }
    }
    PinchHandler {
      target: null

      onScaleChanged: delta => pan.zoomBy(delta, Qt.point(centroid.position.x * root.ratio,
                                                          centroid.position.y * root.ratio))
    }
    TapHandler {
      onDoubleTapped: point => pan.toggleFit(Qt.point(point.position.x * root.ratio, point.position.y
                                                      * root.ratio))
    }
    MouseArea {
      acceptedButtons: Qt.NoButton
      anchors.fill: parent

      onWheel: event => {
        const steps = event.pixelDelta.y !== 0 ? event.pixelDelta.y / 40 : event.angleDelta.y / 120;
        pan.zoomBy(Math.pow(1.1, steps), Qt.point(event.x * root.ratio, event.y * root.ratio));
      }
    }
    Toolbar {
      id: toolbar

      IconButton {
        below: false
        icon: "minus"
        key: "-"
        label: "Smaller"

        onClicked: pan.zoomBy(1 / 1.25, root.middle)
      }
      Item {
        height: 32
        width: 72

        Label {
          anchors.centerIn: parent
          text: `${Math.round(pan.zoom * 100)} %`
        }
        TapHandler {
          onTapped: pan.zoomTo(1, root.middle)
        }
      }
      IconButton {
        below: false
        icon: "plus"
        key: "+"
        label: "Larger"

        onClicked: pan.zoomBy(1.25, root.middle)
      }
      IconButton {
        active: pan.fits
        below: false
        icon: "maximize"
        key: "0"
        label: "Fit into the window"

        onClicked: pan.fit()
      }
      IconButton {
        below: false
        icon: "rotate-ccw"
        key: "R"
        label: "Turn left"

        onClicked: root.turn(-1)
      }
      IconButton {
        below: false
        icon: "rotate-cw"
        key: "r"
        label: "Turn right"

        onClicked: root.turn(1)
      }
      IconButton {
        active: panel.shown
        below: false
        icon: "sliders-horizontal"
        key: "e"
        label: "Edit"
        visible: root.editor?.possible ?? false

        onClicked: panel.open = !panel.open
      }
    }
  }
  EditPanel {
    id: panel

    anchors.bottom: parent.bottom
    anchors.right: parent.right
    anchors.top: parent.top
    editor: root.editor
  }
}
