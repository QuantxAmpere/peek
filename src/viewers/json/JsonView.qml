import QtQuick
import Peek.Shell
import Peek.Text
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Json

// JSON as a tree whose branches open with a click.
Viewer {
  id: root

  readonly property bool broken: (json?.mistake ?? "") !== ""
  readonly property JsonDocument json: document as JsonDocument
  readonly property bool showsSource: broken || wantsSource
  property bool wantsSource: false

  function act(name: string, pressed: bool, held: bool) {
    long.close();
    if (name === "source") {
      if (pressed && !broken) {
        json?.loadSource();
        wantsSource = !wantsSource;
      }
      return;
    }
    (showsSource ? source : tree).act(name, pressed, held);
  }
  function replay() {
    tree.replay();
    source.replay();
  }

  scrollX: (showsSource ? source : tree).sideways.position
  scrollY: (showsSource ? source : tree).scroller.position
  zoom: tree.size.zoom

  onBrokenChanged: {
    if (broken)
      source.goToRow(json.mistakeLine);
  }
  onDocumentChanged: {
    wantsSource = false;
    long.close();
    if (!document)
      return;
    tree.restart();
    source.restart();
    if (broken)
      source.goToRow(json.mistakeLine);
  }

  RowsView {
    id: tree

    anchors.fill: parent
    background: Theme.codeBackground
    bars: Qt.alpha(Theme.codeText, 0.18)
    clickable: (row, x) => (root.json?.tree.linkAt(row, x, characterWidth).toString() ?? "") !== ""
    code: true
    contentWidth: 400 * characterWidth
    rowScale: 1.6
    rows: root.json?.tree ?? null
    visible: !root.showsSource

    onClicked: (row, x, modifiers) => {
      const content = root.json?.tree;
      if (!content || content.toggle(row, modifiers & Qt.ControlModifier))
        return;
      const link = content.linkAt(row, x, characterWidth);
      const text = content.longTextAt(row);
      if (link.toString() !== "")
        Preview.linkOpened(link);
      else if (text !== "")
        long.show(text);
    }
  }
  TextView {
    id: source

    anchors.bottomMargin: note.visible ? note.height + 32 : 0
    anchors.fill: parent
    content: root.showsSource ? root.json?.source ?? null : null
    visible: root.showsSource
  }
  Rectangle {
    anchors.bottom: parent.bottom
    color: Theme.codeBackground
    height: note.height + 32
    visible: root.broken
    width: parent.width

    ErrorNote {
      id: note

      anchors.bottom: parent.bottom
      anchors.bottomMargin: 16
      anchors.horizontalCenter: parent.horizontalCenter
      detail: root.json?.mistake ?? ""
      text: "This is not valid JSON."
      visible: root.broken
      width: Math.min(parent.width - 32, 560)
    }
  }
  LongText {
    id: long
  }
}
