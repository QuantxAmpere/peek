import QtQuick
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Gcode

// Which layers are shown: the upper handle is the one that is being printed, the lower one cuts off what is below.
Item {
  id: root

  readonly property int count: player.gcode?.layers ?? 0
  required property GcodePlayer player
  readonly property int upper: player.layer

  function yOf(layer: int): real {
    return count > 1 ? (1 - layer / (count - 1)) * track.height : 0;
  }

  width: 28

  Rectangle {
    id: track

    anchors.fill: parent
    anchors.leftMargin: 12
    anchors.rightMargin: 12
    color: Theme.codeText
    opacity: 0.2
    radius: 2
  }
  Rectangle {
    color: Theme.code(4)
    height: Math.max(0, root.yOf(root.player.lowest) - y)
    radius: 2
    width: 4
    x: 12
    y: root.yOf(root.upper)
  }
  Handle {
    visible: root.count > 1
    y: root.yOf(root.player.lowest) - 9
  }
  Handle {
    y: root.yOf(root.upper) - 9
  }
  Rectangle {
    anchors.right: parent.left
    anchors.rightMargin: 6
    border.color: Theme.line
    color: Theme.surface
    height: note.height + 12
    radius: 6
    width: note.width + 20
    y: Math.max(0, Math.min(root.height - height, root.yOf(area.holdsLowest ? root.player.lowest :
                                                                              root.upper) - height / 2))

    Column {
      id: note

      readonly property int shown: area.holdsLowest ? root.player.lowest : root.upper

      x: 10
      y: 6

      Label {
        anchors.right: parent.right
        font.weight: Font.DemiBold
        text: `${note.shown + 1} / ${root.count}`
      }
      Label {
        anchors.right: parent.right
        color: Theme.textDim
        text: root.player.gcode?.heightAt(note.shown) ?? ""
      }
      Label {
        anchors.right: parent.right
        color: Theme.textDim
        text: root.player.gcode?.timeAt(root.player.time) ?? ""
      }
    }
  }
  MouseArea {
    id: area

    property bool holdsLowest: false

    function follow() {
      const at = Math.round((1 - Math.max(0, Math.min(1, mouseY / height))) * (root.count - 1));
      if (holdsLowest)
        root.player.lowest = Math.min(at, root.player.layer);
      else
        root.player.layer = at;
    }

    anchors.fill: parent
    anchors.leftMargin: -6
    anchors.rightMargin: -6
    enabled: root.count > 1
    preventStealing: true

    onPositionChanged: follow()
    onPressed: {
      // The nearer one; of two at the same place the one that can move there.
      const above = root.yOf(root.upper);
      const below = root.yOf(root.player.lowest);
      holdsLowest = mouseY > above && Math.abs(mouseY - below) < Math.abs(mouseY - above);
      follow();
    }
    onReleased: holdsLowest = false
    onWheel: event => root.player.layer += Math.sign(event.angleDelta.y)
  }

  component Handle: Rectangle {
    anchors.horizontalCenter: parent.horizontalCenter
    border.color: Theme.codeBackground
    border.width: 2
    color: Theme.code(4)
    height: 18
    radius: 9
    width: 18
  }
}
