import QtQuick
import Peek.Shell
import Peek.Theme

// The frame around all viewers. The window puts them into `viewerHost`.
Rectangle {
  id: root

  readonly property Item viewerHost: host

  color: Theme.background

  Item {
    id: host

    anchors.bottom: parent.bottom
    anchors.left: parent.left
    anchors.right: parent.right
    anchors.top: header.bottom
    clip: true

    OpacityAnimator {
      id: fade

      duration: Motion.quick
      easing: Motion.curve
      from: 0.3
      target: host
      to: 1
    }
  }
  Header {
    id: header

    anchors.left: parent.left
    anchors.right: parent.right
    z: 1
  }
  MessageLine {
  }
  SettingsDialog {
    z: 1
  }
  ResizeEdges {
    z: 2
  }
  ToolTipBox {
    anchors.fill: parent
    z: 3
  }
  Connections {
    function onFadeRequested() {
      if (Motion.enabled)
        fade.restart();
    }

    target: Preview
  }
}
