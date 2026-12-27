import QtQuick
import Peek.Theme

// An icon of the interface in a color of the theme.
Image {
  id: root

  property color color: Theme.text
  required property string name

  fillMode: Image.PreserveAspectFit
  height: 18
  source: name === "" ? "" : `image://lucide/${name}/${root.color.toString().slice(1)}`
  sourceSize: Qt.size(width * Screen.devicePixelRatio, height * Screen.devicePixelRatio)
  width: 18
}
