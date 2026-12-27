pragma ComponentBehavior: Bound

import QtQuick
import Peek.Theme

// One of many values, in as many lines as it takes.
Flow {
  id: root

  // [{value, label}]
  property var options: []
  property string value: ""

  signal chosen(value: string)

  spacing: 6

  Repeater {
    model: root.options

    Rectangle {
      id: chip

      required property var modelData
      readonly property bool selected: modelData.value === root.value

      Accessible.checked: selected
      Accessible.name: modelData.label
      Accessible.role: Accessible.RadioButton
      border.color: selected ? Theme.accent : Theme.line
      color: selected ? Theme.accent : "transparent"
      height: 26
      radius: 6
      width: Math.min(label.implicitWidth + 20, root.width)

      Label {
        id: label

        anchors.centerIn: parent
        color: chip.selected ? Theme.onAccent : Theme.text
        text: chip.modelData.label
        width: Math.min(implicitWidth, parent.width - 20)
      }
      TapHandler {
        onTapped: root.chosen(chip.modelData.value)
      }
    }
  }
}
