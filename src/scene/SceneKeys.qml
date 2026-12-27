import QtQuick
import Peek.Scene

// The keys that all 3D views share.
QtObject {
  id: root

  required property OrbitCamera camera
  property int holdX: 0
  property int holdY: 0

  // False if the key means something else.
  function act(name: string, pressed: bool, held: bool): bool {
    const directions = {
      "left": [-1, 0],
      "right": [1, 0],
      "up": [0, 1],
      "down": [0, -1]
    };
    const slides = {
      "panLeft": [1, 0],
      "panRight": [-1, 0],
      "panUp": [0, 1],
      "panDown": [0, -1]
    };
    if (name in directions) {
      if (held)
        return true;
      const [x, y] = directions[name];
      if (x !== 0)
        holdX = pressed ? x : holdX === x ? 0 : holdX;
      if (y !== 0)
        holdY = pressed ? y : holdY === y ? 0 : holdY;
      camera.hold(holdX, holdY);
      return true;
    }
    const middle = Qt.point(camera.view.width / 2, camera.view.height / 2);
    if (name in slides) {
      if (pressed)
        camera.panBy(Qt.point(slides[name][0] * 40, slides[name][1] * 40));
      return true;
    }
    switch (name) {
    case "zoomIn":
      if (pressed)
        camera.zoomBy(1.15, middle);
      return true;
    case "zoomOut":
      if (pressed)
        camera.zoomBy(1 / 1.15, middle);
      return true;
    case "zoomReset":
      if (pressed && !held)
        camera.reset();
      return true;
    case "fit":
      if (pressed && !held)
        camera.fit();
      return true;
    }
    return false;
  }
  function release() {
    holdX = 0;
    holdY = 0;
    camera.hold(0, 0);
  }
}
