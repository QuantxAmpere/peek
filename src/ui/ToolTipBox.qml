import QtQuick
import Peek.Theme

// The tooltip. Fills the window and draws a box beside the item that ToolTips names, inside of the window.
Item {
  id: root

  Rectangle {
    readonly property rect place: ToolTips.place

    border.color: Theme.line
    color: Theme.surface
    height: 28
    opacity: ToolTips.shown ? 1 : 0
    radius: 6
    visible: opacity > 0 && ToolTips.current !== null
    width: row.width + 20
    x: Math.round(Math.max(8, Math.min(place.x + (place.width - width) / 2, root.width - 8 - width)))
    y: Math.round(ToolTips.current?.below ?? true ? place.y + place.height + 6 : place.y - height - 6)

    Behavior on opacity {
      NumberAnimation {
        duration: Motion.quick
      }
    }

    Row {
      id: row

      anchors.centerIn: parent
      spacing: 8

      Label {
        text: ToolTips.current?.text ?? ""
      }
      Label {
        color: Theme.textDim
        text: ToolTips.current?.key ?? ""
        visible: text !== ""
      }
    }
  }
}
