import QtQuick
import Peek.Theme

// Text of the interface, with figures that all have the same width.
Text {
  color: Theme.text
  elide: Text.ElideRight
  font.family: Theme.fontUi.family
  font.features: ({
                    "tnum": 1
                  })
  font.pixelSize: 13
  textFormat: Text.PlainText
}
