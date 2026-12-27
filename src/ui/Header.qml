import QtQuick
import Peek.Shell
import Peek.Theme

// Icon, name and facts of the file. Dragging it moves the window.
Rectangle {
  id: root

  color: Theme.surface
  height: 44

  DragHandler {
    grabPermissions: PointerHandler.CanTakeOverFromAnything
    target: null

    onActiveChanged: if (active)
                       Preview.moveRequested()
  }
  FileIcon {
    id: fileIcon

    anchors.left: parent.left
    anchors.leftMargin: 12
    anchors.verticalCenter: parent.verticalCenter
    height: 24
    mimeType: Preview.document?.mimeType ?? ""
    width: 24
  }
  Label {
    id: name

    anchors.left: fileIcon.right
    anchors.leftMargin: 10
    anchors.verticalCenter: parent.verticalCenter
    elide: Text.ElideMiddle
    font.pixelSize: 14
    font.weight: Font.DemiBold
    text: Preview.name
    width: Math.min(implicitWidth, right.x - x - 24 - Math.min(facts.implicitWidth, root.width * 0.35))
  }
  // Something was changed and is not in the file yet.
  Rectangle {
    id: dot

    Accessible.name: "Not saved"
    anchors.left: name.right
    anchors.leftMargin: 8
    anchors.verticalCenter: parent.verticalCenter
    color: Theme.accent
    height: 8
    radius: 4
    visible: Preview.document?.unsaved ?? false
    width: 8

    HoverHandler {
      id: dotHover
    }
    ToolTip {
      key: "Ctrl+S"
      shown: dotHover.hovered
      text: "Not saved yet"
    }
  }
  Label {
    id: facts

    anchors.left: name.right
    anchors.leftMargin: dot.visible ? 28 : 16
    anchors.right: right.left
    anchors.rightMargin: 16
    anchors.verticalCenter: parent.verticalCenter
    color: Theme.textDim
    text: Preview.document?.facts ?? ""
  }
  Row {
    id: right

    anchors.right: parent.right
    anchors.rightMargin: 6
    anchors.verticalCenter: parent.verticalCenter
    spacing: 12

    Choice {
      anchors.verticalCenter: parent.verticalCenter
      options: [
        {
          "value": "text",
          "label": "Text"
        },
        {
          "value": "binary",
          "label": "Binary"
        }
      ]
      takesFocus: false
      value: Preview.side
      visible: Preview.side !== ""

      onChosen: value => {
        if (value !== Preview.side)
          Preview.sideSwitched();
      }

      HoverHandler {
        id: sideHover
      }
      ToolTip {
        key: "Tab"
        shown: sideHover.hovered
        text: "Text or bytes"
      }
    }
    Label {
      anchors.verticalCenter: parent.verticalCenter
      color: Theme.textDim
      text: Preview.position
      visible: text !== ""
    }
    IconButton {
      icon: "settings"
      key: ","
      label: "Settings"

      onClicked: Preview.settingsOpen = true
    }
  }
  Rectangle {
    anchors.bottom: parent.bottom
    color: Theme.line
    height: 1
    width: parent.width
  }
}
