import QtQuick
import Peek.Ui

// A list or a tree of files and folders.
RowsView {
  id: root

  property EntryRows entries: null

  clickable: (row, x) => false
  header: entries?.header ?? null
  rowScale: 1.85
  rows: entries

  onClicked: (row, x, modifiers) => entries?.toggle(row, modifiers & Qt.ControlModifier)

  Binding {
    property: "width"
    target: root.entries
    value: root.width - root.gutter - 24
    when: root.entries !== null
  }
}
