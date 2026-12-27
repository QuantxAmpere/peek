import QtQuick
import Peek.Theme
import Peek.Ui

// Shows a text in full that did not fit into its row. A click beside it closes it.
Rectangle {
  id: root

  function close() {
    visible = false;
  }
  function show(text: string) {
    label.text = text;
    area.scroller.jumpTo(0);
    visible = true;
  }

  anchors.fill: parent
  color: Qt.alpha(Theme.background, 0.6)
  visible: false

  TapHandler {
    onTapped: root.close()
  }
  HoverHandler {
    cursorShape: Qt.ArrowCursor
  }
  Rectangle {
    anchors.centerIn: parent
    border.color: Theme.line
    color: Theme.surface
    height: Math.min(parent.height - 64, label.implicitHeight + 40)
    radius: 8
    width: Math.min(parent.width - 64, 820)

    TapHandler {
      gesturePolicy: TapHandler.WithinBounds
    }
    ScrollArea {
      id: area

      anchors.fill: parent
      anchors.margins: 1
      clip: true
      contentHeight: label.implicitHeight + 38

      Label {
        id: label

        elide: Text.ElideNone
        font.pixelSize: 14
        lineHeight: 1.4
        width: parent.width - 48
        wrapMode: Text.Wrap
        x: 24
        y: 19
      }
    }
  }
}
