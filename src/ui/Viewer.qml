import QtQuick
import Peek.Session

// What the window expects from every viewer.
Item {
  // Set by the window; null while the viewer is not in use.
  property Document document: null
  // Where the user is in the document, for `peek --state`.
  property real scrollX: 0
  property real scrollY: 0
  property real turned: 0
  property real zoom: 1

  // A key: `name` as in actionName(), `held` for repetitions. Overridden by the viewers.
  function act(name: string, pressed: bool, held: bool) {
  }

  // The window opens again with the document that it closed with: what built itself up does so once more. Everything else stays
  // as it is. With another document that is up to onDocumentChanged.
  function replay() {
  }

  anchors.fill: parent
}
