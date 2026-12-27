pragma ComponentBehavior: Bound

import QtQuick
import Peek.Theme
import Peek.Ui

// Things with their sizes, each with a bar for its share of the whole.
Column {
  id: root

  property var rows: []

  spacing: 6

  Repeater {
    // The number alone, so that the bars move on while the numbers change, instead of being made again.
    model: root.rows.length

    Item {
      id: row

      readonly property var entry: root.rows[index] ?? null
      required property int index

      height: 24
      width: root.width

      Label {
        anchors.left: parent.left
        anchors.right: size.left
        anchors.rightMargin: 12
        elide: Text.ElideMiddle
        text: (row.entry?.name ?? "") + (row.entry?.folder ? "/" : "")
      }
      Label {
        id: size

        anchors.right: parent.right
        color: Theme.textDim
        text: row.entry?.size ?? ""
      }
      Rectangle {
        anchors.bottom: parent.bottom
        color: Theme.line
        height: 3
        radius: 1.5
        width: parent.width

        Rectangle {
          color: Theme.accent
          height: parent.height
          radius: parent.radius
          width: Math.max(3, parent.width * (row.entry?.share ?? 0))
        }
      }
    }
  }
}
