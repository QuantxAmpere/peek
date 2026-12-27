import QtQuick
import Peek.Theme
import Peek.Ui

// What the ends of the gradient stand for.
Rectangle {
  id: root

  // {low, high}
  property var legend: ({})

  color: Theme.codeBackground
  height: 58
  radius: 6

  Rectangle {
    height: 10
    radius: 5
    width: parent.width - 20
    x: 10
    y: 12

    gradient: Gradient {
      orientation: Gradient.Horizontal

      GradientStop {
        color: Theme.code(4)
        position: 0
      }
      GradientStop {
        color: Theme.code(6)
        position: 0.25
      }
      GradientStop {
        color: Theme.code(2)
        position: 0.5
      }
      GradientStop {
        color: Theme.code(3)
        position: 0.75
      }
      GradientStop {
        color: Theme.code(1)
        position: 1
      }
    }
  }
  Label {
    color: Theme.codeText
    text: root.legend.low ?? ""
    x: 10
    y: 30
  }
  Label {
    anchors.right: parent.right
    anchors.rightMargin: 10
    color: Theme.codeText
    text: root.legend.high ?? ""
    y: 30
  }
}
