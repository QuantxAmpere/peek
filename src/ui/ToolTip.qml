import QtQuick

// What the tooltip says about the parent of this. There is only one tooltip, see ToolTips.
Item {
  id: root

  property bool below: true
  required property string key
  // A click takes the tooltip away until the pointer comes back.
  property bool pressed: false
  required property bool shown
  required property string text

  Component.onDestruction: ToolTips.dismiss(root)
  onPressedChanged: if (pressed)
                      ToolTips.dismiss(root)
  onShownChanged: {
    if (shown)
      ToolTips.enter(root);
    else
      ToolTips.leave(root);
  }
}
