import QtQuick
import Peek.Text
import Peek.Theme
import Peek.Ui

// A table with the names of its columns on top and the numbers of its rows on the left.
Item {
  id: root

  property TableContent content: null
  readonly property alias view: view

  function act(name: string, pressed: bool, held: bool): bool {
    long.close();
    return view.act(name, pressed, held);
  }
  function replay() {
    view.replay();
  }
  function restart() {
    long.close();
    view.restart();
  }

  RowsView {
    id: view

    anchors.fill: parent
    clickable: (row, x) => (root.content?.longTextAt(row, x, view.fontSize) ?? "") !== ""
    contentWidth: (root.content?.tableWidth ?? 0) * fontSize / defaultSize
    header: root.content?.header ?? null
    numbered: true
    rowScale: 1.75
    rows: root.content
    striped: true

    onClicked: (row, x) => {
      const text = root.content?.longTextAt(row, x, view.fontSize) ?? "";
      if (text !== "")
        long.show(text);
    }
  }

  // The edges of the columns.
  MouseArea {
    property int column: -1

    cursorShape: column >= 0 ? Qt.SplitHCursor : Qt.ArrowCursor
    height: view.headerHeight
    hoverEnabled: true
    width: parent.width

    onPositionChanged: event => {
      const x = view.toContent(event.x);
      if (pressed)
        root.content?.resizeColumn(column, x, view.fontSize);
      else
        column = root.content?.edgeAt(x, view.fontSize) ?? -1;
    }
  }
  LongText {
    id: long
  }
}
