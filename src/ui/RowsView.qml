pragma ComponentBehavior: Bound

import QtQuick
import Peek.Blocks
import Peek.Theme

// Scrolls through rows, however many: lines of a text, a tree, a table.
Item {
  id: root

  property color background: Theme.background
  property color bars: Qt.alpha(Theme.text, 0.14)
  property alias bold: lines.bold
  property bool canWrap: false
  readonly property alias characterWidth: lines.characterWidth
  // Where the pointer may click; asks `isClickable(row, x)`.
  property var clickable: null
  property bool code: false
  readonly property real contentHeight: inset + (rows?.count ?? 0) * rowHeight + (header ? 0 : 8)
  property real contentWidth: 0
  // What the widths of columns are measured for.
  readonly property real defaultSize: 13
  readonly property real fontSize: size.pixels
  readonly property real gutter: numbered ? Math.max(3, String(rows?.largestNumber ?? 0).length) * lines.characterWidth
                                            + 28 : padding
  property RowProvider header: null
  readonly property real headerHeight: header ? (rowHeight + 4) * header.count : 0
  // Above the first row.
  property real inset: header ? 0 : 8
  property bool numbered: false
  property real padding: 16
  readonly property real rowHeight: Math.round(fontSize * rowScale)
  property real rowScale: 1.5
  property RowProvider rows: null
  readonly property alias scroller: scroller
  readonly property alias sideways: sideways
  property TextSize size: TextSizes.text
  property alias striped: lines.striped

  signal clicked(row: real, x: real, modifiers: int)

  function act(name: string, pressed: bool, held: bool): bool {
    reveal.finish();
    switch (name) {
    case "left":
    case "right":
      if (!held)
        sideways.hold(!pressed ? 0 : name === "left" ? -1 : 1);
      return true;
    case "zoomIn":
      if (pressed)
        size.zoomBy(1);
      return true;
    case "zoomOut":
      if (pressed)
        size.zoomBy(-1);
      return true;
    case "zoomReset":
      if (pressed)
        size.reset();
      return true;
    case "wrap":
      if (canWrap && pressed && !held)
        Settings.wrapLines = !Settings.wrapLines;
      return canWrap;
    }
    return scroller.act(name, pressed, held);
  }
  function goToRow(row: real) {
    scroller.jumpTo(inset + row * rowHeight - height / 3);
  }

  // Another document: from its beginning, with a short reveal as soon as there is something.
  function restart() {
    scroller.jumpTo(0);
    sideways.jumpTo(0);
    reveal.restart();
  }
  function rowAt(y: real): real {
    const row = Math.floor((y - headerHeight + lines.down) / rowHeight);
    return row >= 0 && row < (rows?.count ?? 0) && y >= headerHeight ? row : -1;
  }
  function toContent(x: real): real {
    return x - gutter + sideways.position;
  }

  // The first row that is seen stays where it is, whoever changes the size.
  onRowHeightChanged: {
    const factor = rowHeight / keep.rowHeight;
    keep.rowHeight = rowHeight;
    if (scroller.position > inset)
      scroller.transform(factor, inset * (1 - factor), contentHeight);
  }

  QtObject {
    id: keep

    property real rowHeight: 1

    Component.onCompleted: rowHeight = root.rowHeight
  }
  Rectangle {
    anchors.fill: parent
    color: root.background
  }
  Scroller {
    id: scroller

    content: root.contentHeight
    item: root
    view: root.height - root.headerHeight
  }
  Scroller {
    id: sideways

    content: root.contentWidth + 32
    item: root
    view: root.width - root.gutter
  }
  Item {
    id: area

    anchors.fill: parent
    anchors.topMargin: root.headerHeight
    clip: true

    // Stripes go through to the edge, so this one is not cut off on the left where nothing covers it.
    Item {
      anchors.fill: parent
      anchors.leftMargin: root.numbered ? root.gutter : 0
      clip: root.numbered

      RowsItem {
        id: lines

        across: sideways.position
        anchors.fill: parent
        anchors.leftMargin: root.numbered ? 0 : root.gutter
        down: scroller.position - root.inset
        fontSize: root.fontSize
        rowHeight: root.rowHeight
        rows: root.rows
      }
    }
    RowsItem {
      anchors.fill: parent
      down: lines.down
      fontSize: root.fontSize
      rowHeight: root.rowHeight
      rows: root.numbered ? numbers : null

      RowNumbers {
        id: numbers

        code: root.code
        of: root.rows
        width: root.gutter - 20
      }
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

      // Bars where the texts are, that turn into them from top to bottom.
      function show() {
        if (!waiting || (root.rows?.count ?? 0) === 0 || root.height <= 0)
          return;
        waiting = false;
        boxes = lines.boxes();
        progress = 0;
        leave.restart();
      }

      anchors.fill: parent
      anchors.leftMargin: root.gutter
      fill: root.bars
      visible: progress < 1

      NumberAnimation {
        id: leave

        duration: Motion.normal
        easing: Motion.curve
        property: "progress"
        target: reveal
        to: 1
      }
      Connections {
        function onCountChanged() {
          reveal.show();
        }

        target: root.rows
      }
    }
  }
  Rectangle {
    color: root.code ? "transparent" : Theme.surface
    height: root.headerHeight
    visible: root.header !== null
    width: parent.width

    Item {
      anchors.fill: parent
      anchors.leftMargin: root.gutter
      clip: true

      RowsItem {
        across: sideways.position
        anchors.fill: parent
        bold: true
        fontSize: root.fontSize
        rowHeight: root.rowHeight + 4
        rows: root.header
      }
    }
    RowsItem {
      anchors.fill: parent
      fontSize: root.fontSize
      rowHeight: root.rowHeight + 4
      rows: root.numbered ? headerNumbers : null

      RowNumbers {
        id: headerNumbers

        code: root.code
        of: root.header
        width: root.gutter - 20
      }
    }
    Rectangle {
      anchors.bottom: parent.bottom
      color: Theme.line
      height: 1
      width: parent.width
    }
  }
  HoverHandler {
    id: hover

    readonly property real row: root.rowAt(point.position.y)

    cursorShape: root.clickable && row >= 0 && root.clickable(row, root.toContent(point.position.x))
                 ? Qt.PointingHandCursor : Qt.ArrowCursor
  }
  TapHandler {
    id: tap

    onTapped: point => {
      const row = root.rowAt(point.position.y);
      if (row >= 0)
        root.clicked(row, root.toContent(point.position.x), tap.point.modifiers);
    }
  }
  MouseArea {
    acceptedButtons: Qt.NoButton
    anchors.fill: parent

    onWheel: event => {
      reveal.finish();
      if (event.modifiers & Qt.ControlModifier) {
        const steps = event.pixelDelta.y !== 0 ? event.pixelDelta.y / 40 : event.angleDelta.y / 120;
        root.size.zoomBy(steps);
        return;
      }
      const across = event.modifiers & Qt.ShiftModifier;
      scroller.wheel(across ? 0 : event.angleDelta.y, across ? 0 : event.pixelDelta.y, event.phase);
      sideways.wheel(across ? event.angleDelta.y || event.angleDelta.x : event.angleDelta.x, event.pixelDelta.x,
                     event.phase);
    }
  }
  ScrollBar {
    scroller: scroller
  }
}
