import QtQuick
import Peek.Blocks
import Peek.Shell
import Peek.Text
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Markdown

// Markdown as a page: one column of text in the middle of the window.
Viewer {
  id: root

  readonly property real column: Math.min(820, width - 64)
  readonly property MarkdownDocument markdown: document as MarkdownDocument
  // Its text is 16 pixels large where other text is 13.
  readonly property real size: TextSizes.text.pixels / 13
  property bool wantsSource: false

  function act(name: string, pressed: bool, held: bool) {
    reveal.finish();
    if (name === "source") {
      if (pressed)
        wantsSource = !wantsSource;
      return;
    }
    if (wantsSource) {
      source.act(name, pressed, held);
      return;
    }
    if (pressed && name === "zoomIn")
      TextSizes.text.zoomBy(1);
    else if (pressed && name === "zoomOut")
      TextSizes.text.zoomBy(-1);
    else if (pressed && name === "zoomReset")
      TextSizes.text.reset();
    else
      scroller.act(name, pressed, held);
  }
  function follow(target: string) {
    if (target.startsWith("#")) {
      const place = flow.anchor(decodeURIComponent(target.slice(1)).toLowerCase());
      if (place >= 0)
        scroller.glideTo(place - 16);
      return;
    }
    const url = root.markdown.follow(target);
    if (url.toString() !== "")
      Preview.linkOpened(url);
  }
  function replay() {
    source.replay();
    reveal.restart();
  }
  function updateView() {
    markdown?.setView(column * Math.max(1, size), size);
  }

  scrollY: wantsSource ? source.scroller.position : scroller.position
  zoom: TextSizes.text.zoom

  onColumnChanged: updateView()
  onDocumentChanged: {
    wantsSource = false;
    if (!document)
      return;
    updateView();
    scroller.jumpTo(0);
    source.restart();
    reveal.restart();
  }
  onSizeChanged: updateView()

  Rectangle {
    anchors.fill: parent
    color: Theme.background
  }
  Scroller {
    id: scroller

    content: flow.contentHeight
    item: root
    view: root.height
  }
  Item {
    anchors.fill: parent
    visible: !root.wantsSource

    FlowItem {
      id: flow

      down: scroller.position
      height: parent.height
      source: root.markdown?.flow ?? null
      width: root.column * Math.max(1, root.size)
      x: Math.max(32, Math.round((parent.width - width) / 2))

      onLayoutChanged: reveal.show()
      onMoved: down => scroller.jumpTo(down)
    }
    Outline {
      id: reveal

      property bool waiting: false

      function finish() {
        waiting = false;
        leave.stop();
        progress = 1;
      }
      function restart() {
        progress = 1;
        waiting = Motion.enabled;
        show();
      }
      function show() {
        if (!waiting || flow.contentHeight === 0 || root.height <= 0)
          return;
        waiting = false;
        boxes = flow.boxes();
        progress = 0;
        leave.restart();
      }

      anchors.fill: flow
      fill: Qt.alpha(Theme.text, 0.14)
      visible: progress < 1

      NumberAnimation {
        id: leave

        duration: Motion.normal
        easing: Motion.curve
        property: "progress"
        target: reveal
        to: 1
      }
    }
    HoverHandler {
      id: hover

      readonly property string link: flow.linkAt(point.position.x - flow.x, point.position.y)

      cursorShape: link !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
    TapHandler {
      onTapped: point => {
        const link = flow.linkAt(point.position.x - flow.x, point.position.y);
        if (link !== "")
          root.follow(link);
      }
    }
    MouseArea {
      acceptedButtons: Qt.NoButton
      anchors.fill: parent

      onWheel: event => {
        reveal.finish();
        if (event.modifiers & Qt.ControlModifier) {
          const steps = event.pixelDelta.y !== 0 ? event.pixelDelta.y / 40 : event.angleDelta.y / 120;
          TextSizes.text.zoomBy(steps);
          return;
        }
        scroller.wheel(event.angleDelta.y, event.pixelDelta.y, event.phase);
      }
    }
    ScrollBar {
      scroller: scroller
    }
  }
  TextView {
    id: source

    anchors.fill: parent
    content: root.wantsSource ? root.markdown?.source ?? null : null
    visible: root.wantsSource
  }
}
