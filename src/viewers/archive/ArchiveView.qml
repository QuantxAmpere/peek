import QtQuick
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Archive

// What is in an archive, as a tree whose folders open with a click.
Viewer {
  id: root

  readonly property ArchiveDocument archive: document as ArchiveDocument

  function act(name: string, pressed: bool, held: bool) {
    entries.act(name, pressed, held);
  }
  function replay() {
    entries.replay();
  }

  scrollY: entries.scroller.position
  zoom: entries.size.zoom

  onDocumentChanged: {
    if (document)
      entries.restart();
  }

  EntriesView {
    id: entries

    anchors.bottomMargin: note.visible ? note.height + 32 : 0
    anchors.fill: parent
    entries: root.archive?.rows ?? null
  }
  ErrorNote {
    id: note

    anchors.bottom: parent.bottom
    anchors.bottomMargin: 16
    anchors.horizontalCenter: parent.horizontalCenter
    detail: root.archive?.noteDetail ?? ""
    text: root.archive?.note ?? ""
    visible: text !== ""
    width: Math.min(parent.width - 32, 560)
  }

  // How much of the file has been read.
  Rectangle {
    anchors.bottom: parent.bottom
    color: Theme.accent
    height: 2
    visible: root.archive?.reading ?? false
    width: parent.width * (root.archive?.progress ?? 0)
  }
}
