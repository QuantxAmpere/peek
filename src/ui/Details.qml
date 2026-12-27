pragma ComponentBehavior: Bound

import QtQuick
import Peek.Theme

// Facts in two columns: what it is, and its value.
Column {
  id: root

  property real labelWidth: 104
  property var rows: []

  Repeater {
    model: root.rows

    Row {
      id: detail

      required property var modelData

      Label {
        color: Theme.textDim
        text: detail.modelData.label
        width: root.labelWidth
      }
      Label {
        text: detail.modelData.value
        width: root.width - root.labelWidth
        wrapMode: Text.Wrap
      }
    }
  }
}
