pragma ComponentBehavior: Bound

import QtQuick
import Peek.Blocks
import Peek.Shell
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Pdf

// All pages of a document below each other.
Viewer {
  id: root

  // Whether there is nothing to see yet.
  readonly property alias blank: surface.blank
  readonly property PdfDocument pdf: document as PdfDocument
  readonly property real ratio: Screen.devicePixelRatio

  function act(name: string, pressed: bool, held: bool) {
    outline.finish();
    pages.act(name, pressed, held);
  }

  scrollX: pages.horizontal.position
  scrollY: pages.vertical.position
  zoom: pages.percent / 100

  onDocumentChanged: outline.restart()

  Rectangle {
    anchors.fill: parent
    color: Theme.surface
  }
  PageNavigator {
    id: pages

    animated: Motion.enabled
    document: root.pdf
    item: root
    ratio: root.ratio
    view: Qt.size(root.width * root.ratio, root.height * root.ratio)
  }
  TileSurface {
    id: surface

    anchors.fill: parent
    center: pages.center
    paperEdge: Theme.line
    provider: root.pdf?.tiles ?? null
    zoom: pages.zoom
  }

  // The paragraphs of the first page, until the page itself takes their place.
  Outline {
    id: outline

    readonly property real unit: pages.zoom / root.ratio
    property bool waiting: true

    function finish() {
      leave.stop();
      waiting = false;
      progress = 1;
    }
    function leaveIfReady() {
      if (!waiting || !(root.document?.ready ?? false) || surface.blank)
        return;
      waiting = false;
      leave.restart();
    }
    function restart() {
      leave.stop();
      waiting = true;
      progress = 0;
      leaveIfReady();
    }

    boxes: root.pdf?.boxes ?? []
    edge: Qt.alpha(Theme.accent, 0.5)
    fill: Qt.alpha(Theme.accent, 0.12)
    height: root.height / unit
    scale: unit
    sheen: -1
    transformOrigin: Item.TopLeft
    visible: progress < 1
    width: root.width / unit
    x: root.width / 2 - pages.center.x * unit
    y: root.height / 2 - pages.center.y * unit

    NumberAnimation {
      id: leave

      duration: Motion.normal
      easing: Motion.curve
      property: "progress"
      target: outline
      to: 1
    }
    NumberAnimation {
      duration: 1400
      from: 0
      loops: Animation.Infinite
      property: "sheen"
      running: outline.waiting && outline.boxes.length > 0 && Motion.enabled
      target: outline
      to: 1
    }
    Connections {
      function onBlankChanged() {
        outline.leaveIfReady();
      }

      target: surface
    }
    Connections {
      function onStageChanged() {
        outline.leaveIfReady();
      }

      target: root.document
    }
  }
  HoverHandler {
    id: hover

    property pdfLinkTarget link

    cursorShape: link.valid ? Qt.PointingHandCursor : drag.active ? Qt.ClosedHandCursor : Qt.ArrowCursor

    onPointChanged: {
      toolbar.wake();
      const at = Qt.point(point.position.x * root.ratio, point.position.y * root.ratio);
      if (root.pdf)
        link = root.pdf.linkAt(pages.contentAt(at));
    }
  }
  DragHandler {
    id: drag

    property point last

    target: null

    onActiveChanged: {
      last = Qt.point(0, 0);
      outline.finish();
      if (!active)
        pages.letGo(Qt.point(centroid.velocity.x * root.ratio, centroid.velocity.y * root.ratio));
    }
    onActiveTranslationChanged: {
      if (!active)
        return;
      pages.dragBy(Qt.point((activeTranslation.x - last.x) * root.ratio, (activeTranslation.y - last.y)
                            * root.ratio));
      last = Qt.point(activeTranslation.x, activeTranslation.y);
    }
  }
  PinchHandler {
    target: null

    onScaleChanged: delta => pages.zoomBy(delta, Qt.point(centroid.position.x * root.ratio,
                                                          centroid.position.y * root.ratio))
  }
  TapHandler {
    onDoubleTapped: point => {
      if (!hover.link.valid)
        pages.toggleWhole(Qt.point(point.position.x * root.ratio, point.position.y * root.ratio));
    }
    onTapped: {
      if (!hover.link.valid)
        return;
      if (hover.link.page >= 0)
        pages.goTo(hover.link.page, hover.link.top);
      else
        Preview.linkOpened(hover.link.url);
    }
  }
  MouseArea {
    acceptedButtons: Qt.NoButton
    anchors.fill: parent

    onWheel: event => {
      outline.finish();
      if (event.modifiers & Qt.ControlModifier) {
        const steps = event.pixelDelta.y !== 0 ? event.pixelDelta.y / 40 : event.angleDelta.y / 120;
        pages.zoomBy(Math.pow(1.1, steps), Qt.point(event.x * root.ratio, event.y * root.ratio));
        return;
      }
      const sideways = event.modifiers & Qt.ShiftModifier;
      const angle = Qt.point(event.angleDelta.x, event.angleDelta.y);
      pages.vertical.wheel(sideways ? 0 : angle.y, sideways ? 0 : event.pixelDelta.y * root.ratio,
                           event.phase);
      pages.horizontal.wheel(sideways ? angle.y || angle.x : angle.x, event.pixelDelta.x * root.ratio,
                             event.phase);
    }
  }
  ScrollBar {
    scroller: pages.vertical
  }
  Toolbar {
    id: toolbar

    IconButton {
      below: false
      icon: "minus"
      key: "-"
      label: "Smaller"

      onClicked: pages.zoomBy(1 / 1.25, Qt.point(pages.view.width / 2, pages.view.height / 2))
    }
    Item {
      height: 32
      width: 56

      Label {
        anchors.centerIn: parent
        text: `${Math.round(pages.percent)} %`
      }
    }
    IconButton {
      below: false
      icon: "plus"
      key: "+"
      label: "Larger"

      onClicked: pages.zoomBy(1.25, Qt.point(pages.view.width / 2, pages.view.height / 2))
    }
    IconButton {
      active: pages.fitsWidth
      below: false
      icon: "maximize"
      key: "0"
      label: "Fit the width"

      onClicked: pages.fitWidth()
    }
  }
}
