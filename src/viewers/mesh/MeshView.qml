import QtQuick
import Peek.Scene
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Mesh

// A mesh that can be turned, on a ground with lines, and how large it is.
Viewer {
  id: root

  readonly property MeshDocument mesh: document as MeshDocument

  function act(name: string, pressed: bool, held: bool) {
    if (keys.act(name, pressed, held))
      return;
    if (name === "wireframe" && pressed && !held)
      view.showsWires = !view.showsWires;
  }
  function revealIfReady() {
    if (reveal.done || !document?.ready)
      return;
    reveal.done = true;
    sweep.stop();
    view.sweep = -1;
    reveal.restart();
  }

  scrollX: orbit.yaw
  scrollY: orbit.pitch
  zoom: orbit.zoom

  onDocumentChanged: {
    reveal.stop();
    reveal.done = false;
    view.reveal = 0;
    view.showsWires = false;
    view.sweep = -1;
    keys.release();
    revealIfReady();
    // Something quick to read does not need it.
    if (document && !reveal.done && Motion.enabled)
      patience.restart();
  }

  Connections {
    function onStageChanged() {
      root.revealIfReady();
    }

    target: root.document
  }
  Timer {
    id: patience

    interval: 150

    onTriggered: {
      if (root.document?.loading)
        sweep.restart();
    }
  }
  NumberAnimation {
    id: reveal

    property bool done: false

    duration: Motion.reveal * 1.5
    easing.type: Easing.InOutCubic
    from: 0
    property: "reveal"
    target: view
    to: 1
  }
  NumberAnimation {
    id: sweep

    duration: 1400
    from: 0
    loops: Animation.Infinite
    property: "sweep"
    target: view
    to: 1
  }
  OrbitCamera {
    id: orbit

    animated: Motion.enabled
    item: root
    view: Qt.size(root.width, root.height)
  }
  SceneKeys {
    id: keys

    camera: orbit
  }
  MeshItem {
    id: view

    property bool showsWires: false

    accent: Theme.accent
    anchors.fill: parent
    background: Theme.background
    camera: orbit
    line: Theme.line
    source: root.mesh?.source ?? null
    text: Theme.text
    wireframe: showsWires ? 1 : 0

    Behavior on wireframe {
      NumberAnimation {
        duration: Motion.normal
      }
    }
  }
  SceneControls {
    anchors.fill: parent
    camera: orbit

    onMoved: toolbar.wake()
  }
  Details {
    id: details

    labelWidth: 88
    opacity: root.document?.ready ? 1 : 0
    rows: root.mesh?.details ?? []
    width: 340
    x: 24
    y: 20

    Behavior on opacity {
      NumberAnimation {
        duration: Motion.slow
      }
    }
  }
  Label {
    anchors.bottom: parent.bottom
    anchors.margins: 20
    anchors.right: parent.right
    color: Theme.textDim
    opacity: details.opacity
    text: `Grid ${root.mesh?.gridStep ?? ""}`
  }
  Toolbar {
    id: toolbar

    IconButton {
      below: false
      icon: "minus"
      key: "-"
      label: "Smaller"

      onClicked: orbit.zoomBy(1 / 1.25, Qt.point(root.width / 2, root.height / 2))
    }
    IconButton {
      below: false
      icon: "plus"
      key: "+"
      label: "Larger"

      onClicked: orbit.zoomBy(1.25, Qt.point(root.width / 2, root.height / 2))
    }
    IconButton {
      active: orbit.fits
      below: false
      icon: "maximize"
      key: "f"
      label: "Fit into the window"

      onClicked: orbit.fit()
    }
    IconButton {
      active: view.showsWires
      below: false
      icon: "box"
      key: "w"
      label: "Show the triangles"

      onClicked: view.showsWires = !view.showsWires
    }
  }
}
