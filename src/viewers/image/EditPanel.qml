pragma ComponentBehavior: Bound

import QtQuick
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Image

// Changes the colors of an image and saves it. Slides in from the right; the image makes room for it.
FocusScope {
  id: root

  // Null for images that cannot be edited.
  required property ImageEditor editor
  property bool open: false
  readonly property bool shown: open && (editor?.possible ?? false)

  clip: true
  visible: width > 0
  width: shown ? 280 : 0

  Behavior on width {
    enabled: Motion.enabled

    NumberAnimation {
      duration: Motion.normal
      easing: Motion.curve
    }
  }

  Keys.onEscapePressed: open = false
  onShownChanged: {
    if (shown)
      brightness.takeFocus();
    else
      focus = false;
  }

  Rectangle {
    anchors.fill: parent
    color: Theme.surface

    Rectangle {
      color: Theme.line
      height: parent.height
      width: 1
    }
  }
  // Clicks and the wheel are not meant for the image.
  MouseArea {
    anchors.fill: parent

    onWheel: event => event.accepted = true
  }
  Column {
    id: column

    spacing: 14
    width: 280 - 32
    x: 16
    y: 12

    Item {
      height: 28
      width: parent.width

      Label {
        anchors.verticalCenter: parent.verticalCenter
        font.pixelSize: 14
        font.weight: Font.DemiBold
        text: "Edit"
      }
      IconButton {
        anchors.right: parent.right
        anchors.rightMargin: -8
        anchors.verticalCenter: parent.verticalCenter
        icon: "x"
        key: "e"
        label: "Close"

        onClicked: root.open = false
      }
    }
    Adjustment {
      id: brightness

      name: "Brightness"
      value: root.editor?.brightness ?? 0

      onMoved: value => root.editor.brightness = value
    }
    Adjustment {
      name: "Contrast"
      value: root.editor?.contrast ?? 0

      onMoved: value => root.editor.contrast = value
    }
    Adjustment {
      enabled: !(root.editor?.gray ?? false)
      name: "Saturation"
      value: root.editor?.saturation ?? 0

      onMoved: value => root.editor.saturation = value
    }
    Adjustment {
      enabled: !(root.editor?.gray ?? false)
      most: 180
      name: "Hue"
      unit: "°"
      value: root.editor?.hue ?? 0

      onMoved: value => root.editor.hue = value
    }
    Item {
      height: 28
      width: parent.width

      Label {
        anchors.verticalCenter: parent.verticalCenter
        text: "Black and white"
      }
      Switch {
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        checked: root.editor?.gray ?? false

        onToggled: checked => root.editor.gray = checked
      }
    }
    TextButton {
      label: "Reset colors"

      onClicked: root.editor.reset()
    }
    Rectangle {
      color: Theme.line
      height: 1
      width: parent.width
    }
    Row {
      spacing: 8
      visible: !question.visible && !place.visible

      TextButton {
        enabled: (root.editor?.unsaved ?? false) && !root.editor.busy
        key: "Ctrl+S"
        label: root.editor?.busy ? "Saving" : "Save"
        primary: true

        onClicked: root.editor.save()
      }
      TextButton {
        enabled: !(root.editor?.busy ?? true)
        key: "Ctrl+Shift+S"
        label: "Save as"

        onClicked: root.editor.saveAs()
      }
    }

    // Another program was faster.
    Column {
      id: question

      spacing: 10
      visible: root.editor?.asksToOverwrite ?? false
      width: parent.width

      Label {
        text: "Another program has changed this file since you opened it."
        width: parent.width
        wrapMode: Text.WordWrap
      }
      Row {
        spacing: 8

        TextButton {
          label: "Overwrite"

          onClicked: root.editor.save(true)
        }
        TextButton {
          label: "Save as"
          primary: true

          onClicked: {
            root.editor.dismiss();
            root.editor.saveAs();
          }
        }
      }
    }

    // Only if the desktop has no dialog for this.
    Column {
      id: place

      spacing: 10
      visible: (root.editor?.pathWanted ?? "") !== ""
      width: parent.width

      // Only the name, without the folder and the ending.
      onVisibleChanged: if (visible)
                          path.takeFocus(path.text.lastIndexOf("/") + 1, path.text.lastIndexOf("."))

      Label {
        text: "Save as"
      }
      TextField {
        id: path

        value: root.editor?.pathWanted ?? ""
        width: parent.width

        onAccepted: text => root.editor.saveTo(text)
      }
      Row {
        spacing: 8

        TextButton {
          enabled: !(root.editor?.busy ?? true)
          label: "Save here"
          primary: true

          onClicked: root.editor.saveTo(path.text)
        }
        TextButton {
          label: "Cancel"

          onClicked: root.editor.dismiss()
        }
      }
    }
  }

  component Adjustment: Item {
    id: adjustment

    property int most: 100
    required property string name
    property string unit: ""
    required property int value

    signal moved(value: int)

    function takeFocus() {
      slider.forceActiveFocus();
    }

    height: 44
    opacity: enabled ? 1 : 0.4
    width: column.width

    Label {
      text: adjustment.name
    }
    Label {
      anchors.right: parent.right
      color: adjustment.value === 0 ? Theme.textDim : Theme.text
      text: {
        const sign = adjustment.value > 0 ? "+" : adjustment.value < 0 ? "−" : "";
        return sign + Math.abs(adjustment.value) + adjustment.unit;
      }
    }
    Slider {
      id: slider

      Accessible.name: adjustment.name
      anchors.bottom: parent.bottom
      from: -adjustment.most
      origin: 0
      step: 1
      takesFocus: true
      to: adjustment.most
      usual: 0
      value: adjustment.value
      width: parent.width

      onMoved: value => adjustment.moved(Math.round(value))
    }
  }
}
