import QtQuick
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Media

// What someone listens to: its cover and names, and its sound as a picture.
Item {
  id: root

  readonly property bool hasCover: media?.covered ?? false
  property MediaDocument media: null
  required property real position
  readonly property alias timeline: timeline

  PictureItem {
    anchors.fill: parent
    blurred: true
    image: root.media?.cover
    opacity: root.hasCover ? 0.18 : 0

    Behavior on opacity {
      OpacityAnimator {
        duration: Motion.slow
      }
    }
  }
  Column {
    anchors.centerIn: parent
    // The control bar is below.
    anchors.verticalCenterOffset: -28
    spacing: 32
    width: parent.width - 96

    Row {
      anchors.horizontalCenter: parent.horizontalCenter
      spacing: 24

      Rectangle {
        border.color: Theme.line
        color: "transparent"
        height: width
        visible: root.hasCover
        width: Math.min(200, root.height * 0.28)

        PictureItem {
          anchors.fill: parent
          anchors.margins: 1
          image: root.media?.cover
        }
      }
      Column {
        anchors.verticalCenter: parent.verticalCenter
        spacing: 6

        Label {
          font.pixelSize: 24
          text: root.media?.title ?? ""
          width: Math.min(implicitWidth, root.width - 360)
        }
        Label {
          font.pixelSize: 15
          text: root.media?.artist ?? ""
          visible: text !== ""
          width: Math.min(implicitWidth, root.width - 360)
        }
        Label {
          color: Theme.textDim
          font.pixelSize: 15
          text: root.media?.album ?? ""
          visible: text !== ""
          width: Math.min(implicitWidth, root.width - 360)
        }
      }
    }
    Timeline {
      id: timeline

      height: Math.min(280, root.height * 0.36)
      media: root.media
      position: root.position
      waveform: true
      width: parent.width
    }
  }
}
