import QtQuick
import Peek.Theme

// One line of text. Return or leaving it takes the new text.
Item {
  id: root

  required property string value

  signal edited(string value)

  function commit() {
    if (input.text !== root.value)
      root.edited(input.text);
  }

  height: 32
  width: 260

  onValueChanged: input.text = value

  Rectangle {
    anchors.fill: parent
    border.color: Theme.line
    color: Theme.background
    radius: 6
  }
  TextInput {
    id: input

    activeFocusOnTab: true
    anchors.fill: parent
    anchors.leftMargin: 10
    anchors.rightMargin: 10
    clip: true
    color: Theme.text
    font.family: Theme.fontMono.family
    font.pixelSize: 12
    font.styleName: Theme.fontMono.styleName
    selectByMouse: true
    selectedTextColor: Theme.onAccent
    selectionColor: Theme.accent
    text: root.value
    verticalAlignment: TextInput.AlignVCenter

    onAccepted: root.commit()
    onActiveFocusChanged: if (!activeFocus)
                            root.commit()
  }
  FocusRing {
    anchors.fill: parent
    control: input
  }
}
