import Peek.Text
import Peek.Ui
import Peek.Viewers.Code

// Source code and other text.
Viewer {
  id: root

  function act(name: string, pressed: bool, held: bool) {
    text.act(name, pressed, held);
  }
  function replay() {
    text.replay();
  }

  scrollY: text.scroller.position
  zoom: text.size.zoom

  onDocumentChanged: {
    if (document)
      text.restart();
  }

  TextView {
    id: text

    anchors.fill: parent
    content: (root.document as CodeDocument)?.content ?? null
  }
}
