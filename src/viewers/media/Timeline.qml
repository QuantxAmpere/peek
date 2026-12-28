pragma ComponentBehavior: Bound

import QtQuick
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Media

// The length of a file from left to right. Pressing and dragging goes to that place.
Item {
  id: root

  readonly property real duration: player?.duration ?? 0
  property MediaDocument media: null
  readonly property Player player: media?.player ?? null
  required property real position
  property bool waveform: false

  function format(seconds: real): string {
    const whole = Math.max(0, Math.floor(seconds));
    const hours = Math.floor(whole / 3600);
    const minutes = Math.floor(whole / 60) % 60;
    const two = number => String(number).padStart(2, "0");
    const start = hours > 0 ? hours + ":" + two(minutes) : String(minutes);
    return start + ":" + two(whole % 60);
  }
  function replay() {
    (sound.item as WaveformItem)?.replay();
  }

  Loader {
    id: sound

    active: root.waveform
    anchors.fill: parent

    sourceComponent: WaveformItem {
      color: Theme.accent
      document: root.media
      duration: root.duration
      growing: Motion.normal
      position: root.position
    }
  }
  Item {
    id: track

    readonly property real played: root.duration > 0 ? Math.min(1, root.position / root.duration) * width : 0

    anchors.left: parent.left
    anchors.right: parent.right
    anchors.verticalCenter: parent.verticalCenter
    height: 4
    visible: !root.waveform

    Rectangle {
      anchors.fill: parent
      color: Theme.text
      opacity: 0.2
      radius: 2
    }
    Rectangle {
      color: Theme.accent
      height: parent.height
      radius: 2
      width: track.played
    }
    Rectangle {
      anchors.verticalCenter: parent.verticalCenter
      color: Theme.accent
      height: 12
      radius: 6
      scale: mouse.containsMouse || mouse.pressed ? 1 : 0.7
      width: 12
      x: track.played - 6

      Behavior on scale {
        ScaleAnimator {
          duration: Motion.quick
        }
      }
    }
  }

  // Where the pointer is, with its time.
  Rectangle {
    id: line

    readonly property bool wanted: mouse.containsMouse || mouse.pressed

    color: Theme.text
    height: root.waveform ? parent.height : 0
    opacity: 0.6
    visible: wanted
    width: 1
    x: Math.max(0, Math.min(root.width - 1, mouse.mouseX))
  }
  Rectangle {
    border.color: Theme.line
    color: Theme.surface
    height: 24
    radius: 6
    visible: line.wanted && root.duration > 0
    width: time.width + 16
    x: Math.max(0, Math.min(root.width - width, mouse.mouseX - width / 2))
    y: -height - 6

    Label {
      id: time

      anchors.centerIn: parent
      text: root.format(Math.max(0, Math.min(1, mouse.mouseX / Math.max(1, root.width))) * root.duration)
    }
  }
  MouseArea {
    id: mouse

    function follow() {
      root.player.scrubTo(mouseX / Math.max(1, width) * root.duration);
    }

    anchors.fill: parent
    cursorShape: Qt.PointingHandCursor
    enabled: root.duration > 0
    hoverEnabled: true
    // Or the picture below would take the pointer to move itself.
    preventStealing: true

    onCanceled: root.player.stopScrubbing()
    onPositionChanged: {
      if (pressed)
        follow();
    }
    onPressed: {
      root.player.startScrubbing();
      follow();
    }
    onReleased: root.player.stopScrubbing()
  }
}
