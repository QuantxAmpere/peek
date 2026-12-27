import QtQuick
import Peek.Theme
import Peek.Ui

// Bytes in rows, in the middle of the window.
RowsView {
  id: root

  property HexRows bytes: null
  readonly property real bytesWidth: (bytes?.columns ?? 0) * characterWidth

  background: Theme.background
  contentWidth: bytesWidth
  padding: Math.max(32, Math.round((width - bytesWidth) / 2))
  rows: bytes
  size: TextSizes.binary
}
