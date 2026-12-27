import QtQuick
import Peek.Text
import Peek.Theme
import Peek.Ui

// The lines of a text with their numbers, on the background of the terminal.
RowsView {
  id: root

  property TextContent content: null

  background: Theme.codeBackground
  bars: Qt.alpha(Theme.codeText, 0.18)
  code: true
  contentWidth: (content?.longestLine ?? 0) * characterWidth
  numbered: true
  rows: content
}
