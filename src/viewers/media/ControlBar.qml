import QtQuick
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Media

// Play, time and volume at the bottom. Leaves while something plays and the mouse rests, unless it has to stay.
Rectangle {
  id: root

  property MediaDocument media: null
  readonly property Player player: media?.player ?? null
  required property real position
  property bool recentlyMoved: false
  readonly property bool shown: stays || recentlyMoved || hover.hovered || !(player?.playing ?? false) || player.scrubbing
  property bool stays: false
  property bool waveform: false
  property bool waveformOffered: false

  signal waveformToggled

  function replay() {
    sound.replay();
  }
  function wake() {
    recentlyMoved = true;
    rest.restart();
  }

  anchors.bottom: parent.bottom
  anchors.bottomMargin: 16
  anchors.horizontalCenter: parent.horizontalCenter
  border.color: Theme.line
  color: Theme.surface
  height: waveform ? 40 + 64 : 40
  opacity: shown ? 1 : 0
  radius: 6
  visible: opacity > 0
  width: Math.min(parent.width - 32, 1000)

  Behavior on height {
    NumberAnimation {
      duration: Motion.normal
      easing: Motion.curve
    }
  }
  Behavior on opacity {
    NumberAnimation {
      duration: Motion.normal
      easing: Motion.curve
    }
  }

  // Clicks between the buttons are not meant for the picture.
  TapHandler {
  }
  HoverHandler {
    id: hover
  }
  Timer {
    id: rest

    interval: 1500

    onTriggered: root.recentlyMoved = false
  }
  Timeline {
    id: sound

    anchors.left: parent.left
    anchors.leftMargin: 12
    anchors.right: parent.right
    anchors.rightMargin: 12
    height: 56
    media: root.media
    position: root.position
    visible: root.waveform && root.height > 100
    waveform: visible
    y: 4
  }
  Item {
    anchors.bottom: parent.bottom
    anchors.bottomMargin: 4
    anchors.left: parent.left
    anchors.leftMargin: 4
    anchors.right: parent.right
    anchors.rightMargin: 12
    height: 32

    IconButton {
      id: play

      below: false
      icon: root.player?.playing ? "pause" : "play"
      key: "s"
      label: root.player?.playing ? "Pause" : "Play"

      onClicked: root.player.toggle()
    }
    Label {
      id: time

      anchors.left: play.right
      anchors.leftMargin: 8
      anchors.verticalCenter: parent.verticalCenter
      horizontalAlignment: Text.AlignRight
      text: line.format(root.position)
      // As wide as it can get, so that nothing moves.
      width: length.implicitWidth
    }
    Timeline {
      id: line

      anchors.left: time.right
      anchors.leftMargin: 14
      anchors.right: length.left
      anchors.rightMargin: 14
      height: parent.height
      media: root.media
      position: root.position
    }
    Label {
      id: length

      anchors.right: waveformButton.left
      anchors.rightMargin: 8
      anchors.verticalCenter: parent.verticalCenter
      color: Theme.textDim
      text: line.format(root.player?.duration ?? 0)
    }
    IconButton {
      id: waveformButton

      active: root.waveform
      anchors.right: volume.left
      below: false
      icon: "audio-lines"
      key: "w"
      label: root.waveform ? "Hide the waveform" : "Show the waveform"
      visible: root.waveformOffered
      width: visible ? 32 : 0

      onClicked: root.waveformToggled()
    }
    VolumeControl {
      id: volume

      anchors.right: parent.right
      player: root.player
    }
  }
  MouseArea {
    acceptedButtons: Qt.NoButton
    anchors.bottom: parent.bottom
    anchors.right: parent.right
    height: 40
    width: volume.width + 12

    onWheel: event => volume.step(event.angleDelta.y > 0 ? 5 : -5)
  }
}
