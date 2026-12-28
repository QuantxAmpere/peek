import QtQuick
import Peek.Ui
import Peek.Viewers.Other

// The bytes of a file, and nothing else.
Viewer {
  id: root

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
    bytes: (root.document as BinaryDocument)?.bytes ?? null
  }
}
