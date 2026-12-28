pragma ComponentBehavior: Bound

import QtQuick
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Other

// What is known about a file, and below that its bytes. Also explains why a file could not be shown.
Viewer {
  id: root

  readonly property OtherDocument file: document as OtherDocument

  function act(name: string, pressed: bool, held: bool) {
    hex.act(name, pressed, held);
  }
  function replay() {
    hex.replay();
  }

  scrollX: hex.sideways.position
  scrollY: hex.scroller.position
  zoom: hex.size.zoom

  onDocumentChanged: {
    if (document)
      hex.restart();
  }

  HexView {
    id: hex

    anchors.fill: parent
    bytes: root.file?.bytes ?? null
    inset: column.height + 64
    padding: column.x
  }
  Item {
    anchors.fill: parent
    clip: true

    Column {
      id: column

      readonly property real room: root.width - 64

      spacing: 32
      width: Math.min(room, Math.max(620, hex.bytesWidth))
      x: Math.max(32, (root.width - width) / 2)
      // Whole pixels, so that text stays sharp.
      y: 32 - Math.round(hex.scroller.position * Screen.devicePixelRatio) / Screen.devicePixelRatio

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
          Details {
            rows: root.file?.details ?? []
            width: parent.width
          }
          Label {
            color: Theme.textDim
            text: `Return opens it with ${root.file?.program ?? ""}`
            topPadding: 12
            visible: (root.file?.program ?? "") !== ""
          }
        }
      }
    }
  }
}
