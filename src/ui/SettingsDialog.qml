pragma ComponentBehavior: Bound

import QtQuick
import Peek.Shell
import Peek.Theme

// All settings in the middle of the dimmed preview. Every change applies and saves at once.
FocusScope {
  id: root

  readonly property bool shown: Preview.settingsOpen

  anchors.fill: parent
  opacity: shown ? 1 : 0
  visible: opacity > 0

  Behavior on opacity {
    NumberAnimation {
      duration: Motion.normal
      easing: Motion.curve
    }
  }

  onShownChanged: {
    if (shown)
      focusChoice.forceActiveFocus();
    else
      focus = false;
  }

  Rectangle {
    anchors.fill: parent
    color: Theme.background
    opacity: 0.7
  }
  MouseArea {
    anchors.fill: parent
    hoverEnabled: true

    onClicked: Preview.settingsOpen = false
    onWheel: event => event.accepted = true
  }
  Rectangle {
    anchors.centerIn: parent
    border.color: Theme.line
    color: Theme.surface
    height: column.height + 48
    radius: 6
    width: Math.min(600, root.width - 32)

    // Clicks inside do not close the dialog.
    MouseArea {
      anchors.fill: parent
    }
    Column {
      id: column

      width: parent.width - 48
      x: 24
      y: 24

      Item {
        height: 40
        width: parent.width

        Label {
          font.pixelSize: 18
          font.weight: Font.DemiBold
          text: "Settings"
        }
        IconButton {
          anchors.right: parent.right
          anchors.rightMargin: -8
          anchors.top: parent.top
          anchors.topMargin: -6
          icon: "x"
          key: "Escape"
          label: "Close"

          onClicked: Preview.settingsOpen = false
        }
      }
      Setting {
        text: "After opening a file, focus"

        Choice {
          id: focusChoice

          options: [
            {
              "value": "program",
              "label": "The program"
            },
            {
              "value": "thunar",
              "label": "Thunar"
            }
          ]
          value: Settings.focusAfterOpen

          onChosen: value => Settings.focusAfterOpen = value
        }
      }
      Setting {
        text: "Hide Thunar after opening a file"

        Switch {
          checked: Settings.hideThunar

          onToggled: checked => Settings.hideThunar = checked
        }
      }
      Setting {
        enabled: Settings.hideThunar
        text: "Bring Thunar back when that window closes"

        Switch {
          checked: Settings.bringThunarBack

          onToggled: checked => Settings.bringThunarBack = checked
        }
      }
      Setting {
        text: "Play video and audio right away"

        Switch {
          checked: Settings.autoplay

          onToggled: checked => Settings.autoplay = checked
        }
      }
      Setting {
        text: "Show the waveform in videos"

        Switch {
          checked: Settings.videoWaveform

          onToggled: checked => Settings.videoWaveform = checked
        }
      }
      Setting {
        text: "Animations"

        Switch {
          checked: Settings.animations

          onToggled: checked => Settings.animations = checked
        }
      }
      Setting {
        enabled: Settings.animations
        text: "Animation of STEP files"

        Choice {
          options: [
            {
              "value": "points",
              "label": "Points, edges, faces"
            },
            {
              "value": "plane",
              "label": "Like STL"
            }
          ]
          value: Settings.stepAnimation

          onChosen: value => Settings.stepAnimation = value
        }
      }
      Setting {
        text: "Terminal for programs that need one"

        TextField {
          value: Settings.terminal

          onEdited: value => Settings.terminal = value
        }
      }
      Setting {
        text: "Text size"

        Stepper {
          largest: 48
          smallest: 6
          unit: "px"
          value: Settings.textSize

          onChosen: value => Settings.textSize = value
        }
      }
      Setting {
        text: "Text size of the binary view"

        Stepper {
          largest: 48
          smallest: 6
          unit: "px"
          value: Settings.binaryTextSize

          onChosen: value => Settings.binaryTextSize = value
        }
      }
      Setting {
        text: "Remember the text size after zooming"

        Switch {
          checked: Settings.rememberZoom

          onToggled: checked => Settings.rememberZoom = checked
        }
      }
    }
  }

  component Setting: Item {
    id: setting

    default property alias control: slot.data
    required property string text

    height: Math.max(36, Math.min(48, (root.height - 112) / 11))

    // Lower in a small window, so that all of them fit.
    opacity: enabled ? 1 : 0.4
    width: parent.width

    Label {
      anchors.left: parent.left
      anchors.right: slot.left
      anchors.rightMargin: 16
      anchors.verticalCenter: parent.verticalCenter
      text: setting.text
    }
    Item {
      id: slot

      anchors.right: parent.right
      anchors.verticalCenter: parent.verticalCenter
      height: childrenRect.height
      width: childrenRect.width
    }
  }
}
