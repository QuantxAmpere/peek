import QtQuick
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Media

// Click the button to be quiet, drag or turn the wheel for everything between.
Row {
  id: root

  property Player player: null
  readonly property int volume: player && !player.muted ? player.volume : 0

  function step(by: int) {
    if (player)
      player.volume = Math.max(0, Math.min(100, (player.muted && by > 0 ? 0 : player.volume) + by));
  }

  IconButton {
    below: false
    icon: root.volume === 0 ? "volume-x" : "volume-2"
    key: "m"
    label: root.player?.muted ? "Sound on" : "Sound off"

    onClicked: root.player.muted = !root.player.muted
  }
  Item {
    id: slider

    readonly property real filled: width * root.volume / 100

    Accessible.name: "Volume"
    Accessible.role: Accessible.Slider
    height: 32
    width: 72

    Rectangle {
      anchors.verticalCenter: parent.verticalCenter
      color: Theme.text
      height: 4
      opacity: 0.2
      radius: 2
      width: parent.width
    }
    Rectangle {
      anchors.verticalCenter: parent.verticalCenter
      color: Theme.text
      height: 4
      radius: 2
      width: slider.filled
    }
    Rectangle {
      anchors.verticalCenter: parent.verticalCenter
      color: Theme.text
      height: 10
      radius: 5
      width: 10
      x: slider.filled - 5
    }
    MouseArea {
      function follow() {
        root.player.volume = Math.round(Math.max(0, Math.min(1, mouseX / width)) * 100);
      }

      anchors.fill: parent
      cursorShape: Qt.PointingHandCursor
      preventStealing: true

      onPositionChanged: follow()
      onPressed: follow()
    }
  }
}
