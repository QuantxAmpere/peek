pragma ComponentBehavior: Bound

import QtQuick
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Folder

// A folder: on the left what is known about it and how much is in it, on the right what is in it.
Viewer {
  id: root

  readonly property FolderDocument folder: document as FolderDocument

  function act(name: string, pressed: bool, held: bool) {
    entries.act(name, pressed, held);
  }
  function replay() {
    entries.replay();
  }

  scrollY: entries.scroller.position
  zoom: entries.size.zoom

  onDocumentChanged: {
    if (!document)
      return;
    facts.scroller.jumpTo(0);
    entries.restart();
  }

  ScrollArea {
    id: facts

    anchors.bottom: parent.bottom
    anchors.left: parent.left
    anchors.top: parent.top
    contentHeight: column.height + 56
    width: Math.round(Math.min(460, root.width * 0.45))

    Column {
      id: column

      spacing: 28
      width: parent.width - 56
      x: 28
      y: 28

      Row {
        spacing: 20
        width: parent.width

        FileIcon {
          height: 72
          mimeType: root.document?.mimeType ?? ""
          width: 72
        }
        Label {
          anchors.verticalCenter: parent.verticalCenter
          font.pixelSize: 22
          font.weight: Font.DemiBold
          maximumLineCount: 3
          text: root.document?.name ?? ""
          width: parent.width - 92
          wrapMode: Text.WrapAnywhere
        }
      }
      Column {
        spacing: 12
        width: parent.width

        Grid {
          columnSpacing: 16
          columns: 2
          rowSpacing: 12

          Total {
            name: "files"
            value: root.folder?.files ?? ""
          }
          Total {
            name: "folders"
            value: root.folder?.folders ?? ""
          }
          Total {
            name: "in all files"
            value: root.folder?.size ?? ""
          }
          Total {
            name: "on the disk"
            value: root.folder?.onDisk ?? ""
          }
        }

        // Moves while it is being counted.
        Rectangle {
          clip: true
          color: Theme.line
          height: 2
          opacity: root.folder?.counting ?? false ? 1 : 0
          width: parent.width

          Behavior on opacity {
            OpacityAnimator {
              duration: Motion.slow
            }
          }

          Rectangle {
            id: light

            color: Theme.accent
            height: parent.height
            width: parent.width / 4

            XAnimator on x {
              duration: 1200
              from: -light.width
              loops: Animation.Infinite
              running: Motion.enabled && root.visible && (root.folder?.counting ?? false)
              to: column.width
            }
          }
        }
        Label {
          color: Theme.warning
          text: root.folder?.leftOut ?? ""
          visible: text !== ""
          width: parent.width
          wrapMode: Text.WordWrap
        }
      }
      Section {
        rows: root.folder?.kinds ?? []
        title: "Kinds"
      }
      Section {
        rows: root.folder?.largest ?? []
        title: "Largest"
      }
      Details {
        rows: root.folder?.details ?? []
        width: parent.width
      }
    }
  }
  Rectangle {
    id: edge

    anchors.bottom: parent.bottom
    anchors.left: facts.right
    anchors.top: parent.top
    color: Theme.line
    width: 1
  }
  EntriesView {
    id: entries

    anchors.bottom: parent.bottom
    anchors.left: edge.right
    anchors.right: parent.right
    anchors.top: parent.top
    entries: root.folder?.rows ?? null
  }
  Label {
    anchors.centerIn: entries
    color: Theme.textDim
    text: "Empty"
    visible: (root.document?.ready ?? false) && entries.entries?.count === 0
  }

  component Section: Column {
    property alias rows: shares.rows
    property string title: ""

    spacing: 8
    visible: rows.length > 0
    width: column.width

    Label {
      color: Theme.textDim
      text: parent.title
    }
    Shares {
      id: shares

      width: parent.width
    }
  }
  component Total: Column {
    property string name: ""
    property string value: ""

    width: (column.width - 16) / 2

    Label {
      font.pixelSize: 22
      text: parent.value
      width: parent.width
    }
    Label {
      color: Theme.textDim
      text: parent.name
    }
  }
}
