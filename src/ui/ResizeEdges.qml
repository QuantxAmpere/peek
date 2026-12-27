pragma ComponentBehavior: Bound

import QtQuick
import Peek.Shell

// The window has no frame of its own, so its edges resize it.
Item {
  id: root

  readonly property int grab: 6

  anchors.fill: parent

  Edge {
    edges: Qt.LeftEdge
    height: root.height
    width: root.grab
  }
  Edge {
    edges: Qt.RightEdge
    height: root.height
    width: root.grab
    x: root.width - width
  }
  Edge {
    edges: Qt.TopEdge
    height: root.grab
    width: root.width
  }
  Edge {
    edges: Qt.BottomEdge
    height: root.grab
    width: root.width
    y: root.height - height
  }
  Repeater {
    model: [Qt.LeftEdge | Qt.TopEdge, Qt.RightEdge | Qt.TopEdge, Qt.LeftEdge | Qt.BottomEdge, Qt.RightEdge
      | Qt.BottomEdge]

    Edge {
      required property int modelData

      edges: modelData
      height: root.grab * 2
      width: root.grab * 2
      x: edges & Qt.RightEdge ? root.width - width : 0
      y: edges & Qt.BottomEdge ? root.height - height : 0
    }
  }

  component Edge: MouseArea {
    required property int edges

    cursorShape: {
      switch (edges) {
      case Qt.LeftEdge:
      case Qt.RightEdge:
        return Qt.SizeHorCursor;
      case Qt.TopEdge:
      case Qt.BottomEdge:
        return Qt.SizeVerCursor;
      case Qt.LeftEdge | Qt.TopEdge:
      case Qt.RightEdge | Qt.BottomEdge:
        return Qt.SizeFDiagCursor;
      }
      return Qt.SizeBDiagCursor;
    }

    onPressed: Preview.resizeRequested(edges)
  }
}
