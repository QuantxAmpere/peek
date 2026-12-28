pragma Singleton
import QtQuick

// Decides when the tooltip is there, and for what. It takes a moment to come. Once it is there, it changes at once from one button
// to the next, so there are never two of them.
Item {
  id: root

  // Still set while the tooltip fades out.
  property ToolTip current: null
  // Where the item is that it belongs to, in the window.
  property rect place
  property bool shown: false
  property ToolTip under: null

  function dismiss(tip: ToolTip) {
    if (under !== tip && current !== tip)
      return;
    under = null;
    rest.stop();
    gap.stop();
    recent.stop();
    shown = false;
  }
  function enter(tip: ToolTip) {
    under = tip;
    gap.stop();
    if (shown || recent.running)
      show();
    else
      rest.restart();
  }
  function leave(tip: ToolTip) {
    if (under !== tip)
      return;
    under = null;
    rest.stop();
    if (shown)
      gap.restart();
  }
  function show() {
    const item = under.parent;
    place = item.mapToItem(null, 0, 0, item.width, item.height);
    current = under;
    shown = true;
  }

  Timer {
    id: rest

    interval: 400

    onTriggered: root.show()
  }
  // The way from one button to the next.
  Timer {
    id: gap

    interval: 100

    onTriggered: {
      root.shown = false;
      recent.restart();
    }
  }
  Timer {
    id: recent

    interval: 400
  }
}
