import QtQuick
import Peek.Scene
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Mesh

// A mesh that can be turned, on a ground with lines, and how large it is. A plane rises through it when it is there. A CAD model
// builds itself up while it is being converted: points, edges, faces. The settings can give it the plane as well.
Viewer {
  id: root

  readonly property string animation: Settings.stepAnimation
  readonly property MeshDocument mesh: document as MeshDocument
  readonly property MeshSource source: mesh?.source ?? null
  readonly property StepDocument step: document as StepDocument
  // It is shown while it comes in, so there is nothing left to reveal when all of it is there.
  property bool streamed: false

  function act(name: string, pressed: bool, held: bool) {
    if (keys.act(name, pressed, held))
      return;
    if (!pressed || held)
      return;
    if (name === "wireframe")
      view.showsWires = !view.showsWires;
    else if (name === "edges")
      view.showsEdges = !view.showsEdges;
  }
  // Faces come after the edges, also if both are there at once.
  function build(pieces: MeshSource) {
    // Until all of it is there, edges may still come.
    if (!streamed || (pieces.hasEdges ? view.drawn < 1 : !document.ready))
      return;
    if (building.to === pieces.triangles && (building.running || view.built === building.to))
      return;
    building.to = pieces.triangles;
    building.restart();
  }
  // Whether there is nothing to see yet. The plane needs all of the model.
  function isWaiting(): bool {
    if (!document)
      return false;
    return streamed ? document.loading : !document.ready;
  }
  function outline(pieces: MeshSource) {
    if (streamed && pieces.hasEdges && view.drawn === 0 && !outlining.running)
      outlining.start();
  }
  // From the beginning, with what is there already. The same whether it is opened for the first time or again.
  function play() {
    stop();
    streamed = document instanceof StepDocument && animation === "points" && (!document.ready || (document as MeshDocument).source.hasEdges);
    reveal.done = false;
    view.reveal = streamed ? 1 : 0;
    view.built = 0;
    view.drawn = 0;
    view.settled = 0;
    view.cloud = streamed ? 1 : 0;
    revealIfReady();
    proceed();
  }
  function proceed() {
    // Not `source`, and not `step`: when the document changes, those may still be the ones before.
    const pieces = (document as MeshDocument)?.source;
    if (!pieces)
      return;
    outline(pieces);
    settle(pieces);
    build(pieces);
  }
  function replay() {
    if (document?.ready)
      play();
  }
  function revealIfReady() {
    if (!isWaiting()) {
      sweep.stop();
      view.sweep = -1;
    }
    if (reveal.done || !document?.ready)
      return;
    reveal.done = true;
    if (streamed)
      return;
    view.built = 1e18;
    view.drawn = 1;
    reveal.restart();
  }
  function settle(pieces: MeshSource) {
    if (streamed && pieces.cloudKnowsEdges && view.settled === 0 && !settling.running)
      settling.start();
  }
  function stop() {
    reveal.stop();
    building.stop();
    settling.stop();
    outlining.stop();
  }

  scrollX: orbit.yaw
  scrollY: orbit.pitch
  zoom: orbit.zoom

  onAnimationChanged: {
    if (document instanceof StepDocument)
      replay();
  }
  onDocumentChanged: {
    view.showsWires = false;
    view.showsEdges = true;
    view.sweep = -1;
    keys.release();
    play();
    // Something quick to read does not need it.
    if (document && !reveal.done && Motion.enabled)
      patience.restart();
  }

  Connections {
    function onStageChanged() {
      root.revealIfReady();
      root.proceed();
    }

    target: root.document
  }
  Connections {
    function onChanged() {
      root.proceed();
    }

    target: root.source
  }
  Timer {
    id: patience

    interval: 150

    onTriggered: {
      if (root.isWaiting())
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
  // As many triangles as have arrived, one after the other.
  NumberAnimation {
    id: building

    duration: Motion.reveal
    easing.type: Easing.OutCubic
    property: "built"
    target: view
  }
  // The points move to the edges and are gone.
  ParallelAnimation {
    id: settling

    NumberAnimation {
      duration: Motion.reveal * 1.2
      from: 0
      property: "settled"
      target: view
      to: 1
    }
    SequentialAnimation {
      PauseAnimation {
        duration: Motion.reveal * 0.6
      }
      NumberAnimation {
        duration: Motion.reveal * 0.6
        from: 1
        property: "cloud"
        target: view
        to: 0
      }
    }
  }
  // The edges, and then the faces that have arrived until then.
  SequentialAnimation {
    id: outlining

    NumberAnimation {
      duration: Motion.reveal
      from: 0
      property: "drawn"
      target: view
      to: 1
    }
    ScriptAction {
      script: root.proceed()
    }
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

    property real drawn: 1
    property real outlined: showsEdges ? 1 : 0
    property bool showsEdges: true
    property bool showsWires: false

    accent: Theme.accent
    anchors.fill: parent
    background: Theme.background
    camera: orbit
    edges: outlined * drawn
    line: Theme.line
    // Goes up through the points, as far as the conversion is.
    scan: root.streamed && !(root.source?.hasEdges ?? false) ? root.step?.progress ?? 0 : -1
    source: root.source
    text: Theme.text
    wireframe: showsWires ? 1 : 0

    Behavior on outlined {
      NumberAnimation {
        duration: Motion.slow
      }
    }
    Behavior on scan {
      enabled: view.scan >= 0 && (root.document?.loading ?? false)

      NumberAnimation {
        duration: Motion.reveal
      }
    }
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
  HoverHandler {
    id: hover

    readonly property point at: point.position

    function look() {
      if (!root.step)
        return;
      if (hovered && point.pressedButtons === Qt.NoButton)
        root.step.probe(orbit.eye(), orbit.rayAt(at), view.showsEdges ? 6 * orbit.pixel() : 0);
      else
        root.step.stopProbing();
    }

    onHoveredChanged: look()
    onPointChanged: look()
  }
  Rectangle {
    border.color: Theme.line
    color: Theme.surface
    height: 28
    radius: 6
    visible: (root.step?.probed ?? "") !== ""
    width: probed.width + 20
    x: Math.min(hover.at.x + 16, root.width - width - 8)
    y: Math.min(hover.at.y + 16, root.height - height - 8)

    Label {
      id: probed

      anchors.centerIn: parent
      text: root.step?.probed ?? ""
    }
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
      active: view.showsEdges
      below: false
      icon: "box"
      key: "e"
      label: "Show the edges"
      visible: root.source?.hasEdges ?? false

      onClicked: view.showsEdges = !view.showsEdges
    }
    IconButton {
      active: view.showsWires
      below: false
      icon: "triangle"
      key: "w"
      label: "Show the triangles"

      onClicked: view.showsWires = !view.showsWires
    }
  }
}
