pragma ComponentBehavior: Bound

import QtQuick
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Other

// What is known about a file, and its first bytes. Also explains why a file could not be shown.
Viewer {
  id: root

  readonly property OtherDocument file: document as OtherDocument

  function act(name: string, pressed: bool, held: bool) {
    switch (name) {
    case "zoomIn":
      if (pressed)
        zoom = Math.min(3, zoom * 1.1);
      return;
    case "zoomOut":
      if (pressed)
        zoom = Math.max(0.5, zoom / 1.1);
      return;
    case "zoomReset":
      zoom = 1;
      return;
    }
    scroll.act(name, pressed, held);
  }

  scrollY: scroll.scroller.position

  onDocumentChanged: {
    if (document)
      scroll.scroller.jumpTo(0);
  }

  ScrollArea {
    id: scroll

    anchors.fill: parent
    contentHeight: column.height + 64

    Column {
      id: column

      readonly property real room: root.width - 64

      spacing: 32
      width: Math.min(room, Math.max(620, hex.width))
      x: Math.max(32, (root.width - width) / 2)
      y: 32

      ErrorNote {
        detail: root.document?.errorDetail ?? ""
        text: root.document?.errorText || (root.file?.note ?? "")
        visible: text !== ""
        width: parent.width
      }
      Row {
        spacing: 32

        FileIcon {
          height: 128
          mimeType: root.document?.mimeType ?? ""
          width: 128
        }
        Column {
          spacing: 4
          width: column.width - 160

          Label {
            font.pixelSize: 22
            font.weight: Font.DemiBold
            maximumLineCount: 3
            text: root.document?.name ?? ""
            width: parent.width
            wrapMode: Text.WrapAnywhere
          }
          Label {
            bottomPadding: 12
            color: Theme.textDim
            text: root.file?.kind ?? ""
          }
          Repeater {
            model: root.file?.details ?? []

            Row {
              id: detail

              required property var modelData

              Label {
                color: Theme.textDim
                text: detail.modelData.label
                width: 104
              }
              Label {
                text: detail.modelData.value
                width: column.width - 160 - 104
                wrapMode: Text.WrapAnywhere
              }
            }
          }
          Label {
            color: Theme.textDim
            text: `Return opens it with ${root.file?.program ?? ""}`
            topPadding: 12
            visible: (root.file?.program ?? "") !== ""
          }
        }
      }
      Item {
        id: hex

        height: offsets.height
        visible: offsets.text !== ""
        width: offsets.width + 24 + printable.width

        Bytes {
          id: offsets

          color: Theme.textDim
          text: root.file?.hexOffsets ?? ""
        }
        Bytes {
          id: printable

          anchors.left: offsets.right
          anchors.leftMargin: 24
          color: Theme.text
          text: root.file?.hexPrintable ?? ""
        }
        Bytes {
          anchors.left: printable.left
          color: Theme.textDim
          text: root.file?.hexZero ?? ""
        }
        Bytes {
          anchors.left: printable.left
          color: Theme.accent
          text: root.file?.hexOther ?? ""
        }
      }
    }
  }

  component Bytes: Text {
    font.family: Theme.fontMono.family
    font.pixelSize: Math.round(13 * root.zoom)
    font.styleName: Theme.fontMono.styleName
    lineHeight: 1.35
    textFormat: Text.PlainText
  }
}
