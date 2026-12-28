import QtQuick
import Peek.Shell
import Peek.Theme

// Goes to the other files, and says which one of them this is.
Row {
  id: root

  spacing: 4

  IconButton {
    enabled: Preview.count === 0 || Preview.index > 0
    icon: "chevron-left"
    key: "U"
    label: "Previous file"

    onClicked: Preview.stepped(-1)
  }
  Label {
    anchors.verticalCenter: parent.verticalCenter
    color: Theme.textDim
    horizontalAlignment: Text.AlignHCenter
    text: `${Preview.index + 1} / ${Preview.count}`
    visible: Preview.count > 0
    // As wide as at the last file, so that the buttons stay under the pointer.
    width: widest.implicitWidth

    Label {
      id: widest

      text: `${Preview.count} / ${Preview.count}`
      visible: false
    }
  }
  IconButton {
    enabled: Preview.count === 0 || Preview.index < Preview.count - 1
    icon: "chevron-right"
    key: "P"
    label: "Next file"

    onClicked: Preview.stepped(1)
  }
}
