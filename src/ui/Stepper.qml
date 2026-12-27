import QtQuick
import Peek.Theme

// A whole number with a button for less and one for more. The arrow keys do the same.
Item {
  id: root

  required property int largest
  required property int smallest
  property string unit: ""
  required property int value

  signal chosen(int value)

  function step(by: int) {
    const next = Math.max(smallest, Math.min(largest, value + by));
    if (next !== value)
      chosen(next);
  }

  Accessible.role: Accessible.SpinBox
  activeFocusOnTab: true
  height: 32
  width: row.width

  Keys.onDownPressed: step(-1)
  Keys.onLeftPressed: step(-1)
  Keys.onPressed: event => {
    if (event.text !== "+" && event.text !== "-")
      return;
    event.accepted = true;
    step(event.text === "+" ? 1 : -1);
  }
  Keys.onRightPressed: step(1)
  Keys.onUpPressed: step(1)

  Rectangle {
    anchors.fill: parent
    border.color: Theme.line
    color: Theme.background
    radius: 6
  }
  Row {
    id: row

    IconButton {
      icon: "minus"
      label: "Smaller"

      onClicked: {
        root.forceActiveFocus();
        root.step(-1);
      }
    }
    Label {
      anchors.verticalCenter: parent.verticalCenter
      horizontalAlignment: Text.AlignHCenter
      text: `${root.value} ${root.unit}`
      width: 56
    }
    IconButton {
      icon: "plus"
      label: "Larger"

      onClicked: {
        root.forceActiveFocus();
        root.step(1);
      }
    }
  }
  FocusRing {
    control: root
  }
}
