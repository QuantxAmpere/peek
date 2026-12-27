import QtQuick
import Peek.Theme

// One sentence about what went wrong, with what the system said in small print.
Rectangle {
  id: root

  property string detail: ""
  required property string text

  border.color: Theme.line
  color: Theme.surface
  height: lines.height + 32
  radius: 6

  Icon {
    id: icon

    anchors.left: parent.left
    anchors.leftMargin: 16
    anchors.verticalCenter: parent.verticalCenter
    color: Theme.warning
    height: 24
    name: "triangle-alert"
    width: 24
  }
  Column {
    id: lines

    anchors.left: icon.right
    anchors.leftMargin: 16
    anchors.right: parent.right
    anchors.rightMargin: 16
    anchors.verticalCenter: parent.verticalCenter
    spacing: 4

    Label {
      font.pixelSize: 15
      text: root.text
      width: parent.width
      wrapMode: Text.Wrap
    }
    Label {
      color: Theme.textDim
      font.pixelSize: 12
      text: root.detail
      visible: text !== ""
      width: parent.width
      wrapMode: Text.Wrap
    }
  }
}
