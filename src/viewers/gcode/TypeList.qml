pragma ComponentBehavior: Bound

import QtQuick
import Peek.Theme
import Peek.Ui

// What the lines are for, with the time that each kind takes. A click hides a kind or shows it again.
Rectangle {
  id: root

  // Bits of the types that are not shown.
  property int hiddenTypes: 0
  // [{type, name, time, percent, share}]
  property var types: []

  signal toggled(type: int)

  color: Theme.codeBackground
  height: list.height + 16
  radius: 6

  Column {
    id: list

    width: parent.width - 20
    x: 10
    y: 8

    Repeater {
      model: root.types

      Item {
        id: row

        readonly property color ink: Theme.code[[3, 11, 4, 1, 5, 9, 12, 7, 2, 6, 8][modelData.type]]
        required property var modelData
        readonly property bool shown: (root.hiddenTypes >> modelData.type & 1) === 0

        Accessible.checked: shown
        Accessible.name: modelData.name
        Accessible.role: Accessible.CheckBox
        height: 34
        opacity: shown ? 1 : 0.35
        width: list.width

        Behavior on opacity {
          NumberAnimation {
            duration: Motion.quick
          }
        }

        Label {
          color: Theme.codeText
          text: row.modelData.name
          y: 4
        }
        Label {
          anchors.right: percent.left
          anchors.rightMargin: 10
          color: Theme.codeText
          opacity: 0.7
          text: row.modelData.time
          y: 4
        }
        Label {
          id: percent

          anchors.right: parent.right
          color: Theme.codeText
          horizontalAlignment: Text.AlignRight
          text: row.modelData.percent
          width: 38
          y: 4
        }
        Rectangle {
          color: row.ink
          height: 4
          opacity: 0.25
          radius: 2
          width: parent.width
          y: 25
        }
        Rectangle {
          color: row.ink
          height: 4
          radius: 2
          width: Math.max(4, parent.width * row.modelData.share)
          y: 25
        }
        HoverHandler {
          cursorShape: Qt.PointingHandCursor
        }
        TapHandler {
          onTapped: root.toggled(row.modelData.type)
        }
      }
    }
  }
}
