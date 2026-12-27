pragma ComponentBehavior: Bound

import QtQuick
import Peek.Theme

// One of a few values, next to each other. The arrow keys go through them, Return takes the next one.
Item {
  id: root

  // [{value, label}]
  required property var options
  required property string value

  signal chosen(string value)

  function step(by: int) {
    const now = options.findIndex(option => option.value === value);
    const next = Math.max(0, Math.min(options.length - 1, now + by));
    if (next !== now)
      chosen(options[next].value);
  }

  activeFocusOnTab: true
  height: 32
  width: row.width + 4

  Keys.onLeftPressed: step(-1)
  Keys.onReturnPressed: {
    const now = options.findIndex(option => option.value === value);
    chosen(options[(now + 1) % options.length].value);
  }
  Keys.onRightPressed: step(1)

  Rectangle {
    anchors.fill: parent
    border.color: Theme.line
    color: Theme.background
    radius: 6
  }
  Row {
    id: row

    x: 2
    y: 2

    Repeater {
      model: root.options

      Rectangle {
        id: option

        required property var modelData
        readonly property bool selected: modelData.value === root.value

        Accessible.checked: selected
        Accessible.name: modelData.label
        Accessible.role: Accessible.RadioButton
        color: selected ? Theme.accent : "transparent"
        height: 28
        radius: 5
        width: label.implicitWidth + 24

        Label {
          id: label

          anchors.centerIn: parent
          color: option.selected ? Theme.onAccent : Theme.text
          text: option.modelData.label
        }
        TapHandler {
          onTapped: {
            root.forceActiveFocus();
            root.chosen(option.modelData.value);
          }
        }
      }
    }
  }
  FocusRing {
    control: root
  }
}
