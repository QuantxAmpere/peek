import QtQuick
import Peek.Scene
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Gcode

// Plays the print, and goes through the moves of the upper layer.
Rectangle {
  id: root

  required property OrbitCamera camera
  required property GcodePlayer player
  property bool travels: false

  signal travelsToggled

  border.color: Theme.line
  color: Theme.surface
  height: 40
  radius: 6

  // Clicks between the buttons are not meant for the picture.
  TapHandler {
  }
  IconButton {
    id: play

    below: false
    icon: root.player.playing ? "pause" : "play"
    key: "s"
    label: root.player.playing ? "Pause" : "Print it"
    x: 4
    y: 4

    onClicked: root.player.toggle()
  }
  Slider {
    anchors.left: play.right
    anchors.leftMargin: 12
    anchors.right: rates.left
    anchors.rightMargin: 16
    anchors.verticalCenter: parent.verticalCenter
    from: 0
    to: 1
    usual: 1
    value: root.player.part

    onMoved: value => root.player.part = value
  }
  Chips {
    id: rates

    anchors.right: buttons.left
    anchors.rightMargin: 8
    anchors.verticalCenter: parent.verticalCenter
    options: [
      {
        "value": "0",
        "label": "30 s"
      },
      {
        "value": "1",
        "label": "1x"
      },
      {
        "value": "10",
        "label": "10x"
      },
      {
        "value": "60",
        "label": "60x"
      }
    ]
    value: String(root.player.rate)

    // As wide as all of them in one line.
    width: 218

    onChosen: value => root.player.rate = Number(value)
  }
  Row {
    id: buttons

    anchors.right: parent.right
    anchors.rightMargin: 4
    y: 4

    IconButton {
      active: root.travels
      below: false
      icon: "route"
      key: "t"
      label: "Show travel moves"

      onClicked: root.travelsToggled()
    }
    IconButton {
      active: root.camera.fits
      below: false
      icon: "maximize"
      key: "f"
      label: "Fit into the window"

      onClicked: root.camera.fit()
    }
  }
}
