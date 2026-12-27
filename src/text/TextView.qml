import QtQuick
import Peek.Text
import Peek.Theme
import Peek.Ui

// The lines of a text with their numbers, on the background of the terminal. Long ones go on in the next row if that is
// wanted.
RowsView {
  id: root

  readonly property int columns: Settings.wrapLines && width > 0 ? Math.max(20, Math.floor((width - gutter
                                                                                            - 16) / characterWidth)) :
                                                                   0
  property TextContent content: null

  background: Theme.codeBackground
  bars: Qt.alpha(Theme.codeText, 0.18)
  canWrap: true
  code: true
  contentWidth: (content?.longestLine ?? 0) * characterWidth
  numbered: true
  rows: content

  onColumnsChanged: if (content)
                      content.columns = columns
  onContentChanged: if (content)
                      content.columns = columns

  // The line at the top stays there.
  Connections {
    property real line: 0

    function onAboutToWrap() {
      line = root.content.lineOf(Math.max(0, root.scroller.position - root.inset) / root.rowHeight);
    }
    function onWrapped() {
      if (root.scroller.position > root.inset)
        root.scroller.jumpTo(root.inset + root.content.rowOf(line) * root.rowHeight);
    }

    target: root.content
  }
}
