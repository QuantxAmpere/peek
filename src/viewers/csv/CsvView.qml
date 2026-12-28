import Peek.Text
import Peek.Ui
import Peek.Viewers.Csv

// A table with separated values.
Viewer {
  id: root

  function act(name: string, pressed: bool, held: bool) {
    table.act(name, pressed, held);
  }
  function replay() {
    table.replay();
  }

  scrollX: table.view.sideways.position
  scrollY: table.view.scroller.position
  zoom: table.view.size.zoom

  onDocumentChanged: {
    if (document)
      table.restart();
  }

  TableView {
    id: table

    anchors.fill: parent
    content: (root.document as CsvDocument)?.content ?? null
  }
}
