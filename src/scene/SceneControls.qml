import QtQuick
import Peek.Scene
import Peek.Theme

// The mouse in a 3D view: dragging turns the model, with Shift or the middle button it moves, the wheel zooms.
Item {
  id: root

  required property OrbitCamera camera

  // Something was done with the mouse.
  signal moved
  signal tapped(position: point)

  HoverHandler {
    cursorShape: turn.active || slide.active || shifted.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor

    onPointChanged: root.moved()
  }
  DragHandler {
    id: turn

    property point last

    acceptedButtons: Qt.LeftButton
    acceptedModifiers: Qt.NoModifier
    target: null

    onActiveChanged: {
      last = Qt.point(0, 0);
      if (!active)
        root.camera.letGo(Qt.point(centroid.velocity.x, centroid.velocity.y));
    }
    onActiveTranslationChanged: {
      if (!active)
        return;
      root.camera.turnBy(Qt.point(activeTranslation.x - last.x, activeTranslation.y - last.y));
      last = Qt.point(activeTranslation.x, activeTranslation.y);
    }
  }
  Slide {
    id: slide

    acceptedButtons: Qt.MiddleButton
    camera: root.camera
  }
  Slide {
    id: shifted

    acceptedButtons: Qt.LeftButton
    acceptedModifiers: Qt.ShiftModifier
    camera: root.camera
  }
  PinchHandler {
    target: null

    onScaleChanged: delta => root.camera.zoomBy(delta, centroid.position)
  }
  TapHandler {
    onDoubleTapped: root.camera.fit()
    onTapped: point => root.tapped(point.position)
  }
  MouseArea {
    acceptedButtons: Qt.NoButton
    anchors.fill: parent

    onWheel: event => {
      const steps = event.pixelDelta.y !== 0 ? event.pixelDelta.y / 40 : event.angleDelta.y / 120;
      root.camera.zoomBy(Math.pow(1.15, steps), Qt.point(event.x, event.y));
    }
  }

  component Slide: DragHandler {
    id: handler

    required property OrbitCamera camera
    property point last

    target: null

    onActiveChanged: last = Qt.point(0, 0)
    onActiveTranslationChanged: {
      if (!active)
        return;
      handler.camera.panBy(Qt.point(activeTranslation.x - last.x, activeTranslation.y - last.y));
      last = Qt.point(activeTranslation.x, activeTranslation.y);
    }
  }
}
