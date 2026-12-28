pragma ComponentBehavior: Bound

import QtQuick
import Peek.Text
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Office

// A spreadsheet, with a tab for each sheet at the bottom.
Viewer {
  id: root

  readonly property SheetDocument book: document as SheetDocument

  function act(name: string, pressed: bool, held: bool) {
    if (name === "nextSheet" || name === "previousSheet") {
      const count = book?.sheets.length ?? 0;
      if (pressed && count > 1)
        show((book.sheet + (name === "nextSheet" ? 1 : count - 1)) % count);
      return;
    }
    table.act(name, pressed, held);
  }
  function replay() {
    table.replay();
  }
  function show(index: int) {
    book.sheet = index;
    table.restart();
  }

  scrollX: table.view.sideways.position
  scrollY: table.view.scroller.position
  zoom: table.view.size.zoom

  onDocumentChanged: {
    if (document)
      table.restart();
  }

  TableView {
    id: table

    anchors.bottom: tabs.top
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: parent.top
    content: root.book?.content ?? null
  }
  Rectangle {
    id: tabs

    anchors.bottom: parent.bottom
    color: Theme.surface
    height: visible ? 36 : 0
    visible: list.count > 1
    width: parent.width

    Rectangle {
      color: Theme.line
      height: 1
      width: parent.width
    }
    ListView {
      id: list

      anchors.fill: parent
      anchors.leftMargin: 8
      anchors.rightMargin: 8
      anchors.topMargin: 1
      currentIndex: root.book?.sheet ?? -1
      highlightMoveDuration: Motion.normal
      model: root.book?.sheets ?? []
      orientation: ListView.Horizontal
      spacing: 4

      delegate: Rectangle {
        id: tab

        required property int index
        required property string modelData
        readonly property bool selected: ListView.isCurrentItem

        Accessible.name: modelData
        Accessible.role: Accessible.PageTab
        Accessible.selected: selected
        color: selected ? Theme.accent : hover.hovered ? Theme.background : "transparent"
        height: 26
        radius: 6
        width: name.implicitWidth + 24
        y: 5

        Label {
          id: name

          anchors.centerIn: parent
          color: tab.selected ? Theme.onAccent : Theme.text
          text: tab.modelData
        }
        HoverHandler {
          id: hover
        }
        TapHandler {
          onTapped: root.show(tab.index)
        }
      }
    }
  }
  Waiting {
    anchors.centerIn: parent
    text: "LibreOffice is converting it"
    waiting: root.book?.converting ?? false
  }
}
