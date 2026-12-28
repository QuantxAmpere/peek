import QtQuick
import Peek.Scene
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Gcode

// A print: turn it, go through its layers and moves, or watch how it is made.
Viewer {
  id: root

  readonly property GcodeDocument gcode: document as GcodeDocument
  property int heldFor: 0
  property int hiddenTypes: 0

  function act(name: string, pressed: bool, held: bool) {
    heldFor = held ? heldFor + 1 : 0;
    // The longer a key is held, the faster it goes.
    const step = heldFor > 60 ? 5 : heldFor > 25 ? 2 : 1;
    const layers = {
      "up": step,
      "down": -step,
      "pageUp": 10,
      "pageDown": -10,
      "start": -1e6,
      "end": 1e6
    };
    if (name in layers) {
      if (pressed)
        moment.layer = Math.max(0, Math.min((gcode?.layers ?? 1) - 1, moment.layer + layers[name]));
      return;
    }
    if (name === "left" || name === "right") {
      if (pressed)
        moment.stepMove(name === "left" ? -step : step);
      return;
    }
    if (pressed && !held) {
      switch (name) {
      case "play":
        moment.toggle();
        return;
      case "colors":
        nextColors();
        return;
      case "travels":
        view.showsTravels = !view.showsTravels;
        return;
      }
    }
    keys.act(name, pressed, held);
  }
  function nextColors() {
    const modes = gcode?.colorModes ?? [];
    if (modes.length === 0)
      return;
    const at = modes.findIndex(mode => Number(mode.value) === gcode.colorMode);
    gcode.colorMode = Number(modes[(at + 1) % modes.length].value);
  }
  function replay() {
    bed.restart();
    moment.replay();
  }

  scrollX: orbit.yaw
  scrollY: moment.layer
  turned: moment.part * 100
  zoom: orbit.zoom

  onDocumentChanged: {
    hiddenTypes = 0;
    view.showsTravels = false;
    keys.release();
    bed.restart();
  }

  NumberAnimation {
    id: bed

    duration: Motion.reveal
    easing: Motion.curve
    from: 0
    property: "bedDrawn"
    target: view
    to: 1
  }
  OrbitCamera {
    id: orbit

    animated: Motion.enabled
    item: root
    view: Qt.size(root.width, root.height)
  }
  SceneKeys {
    id: keys

    camera: orbit
  }
  GcodePlayer {
    id: moment

    animated: Motion.enabled
    gcode: root.gcode
    item: root
  }
  GcodeItem {
    id: view

    property bool showsTravels: false

    accent: Theme.code[4]
    anchors.fill: parent
    // The colors of the lines are those of the terminal, so they are shown on its background.
    background: Theme.codeBackground
    camera: orbit
    colorDuration: Motion.reveal
    dimming: moment.atEnd || moment.playing || moment.building ? 0 : 0.45
    hiddenTypes: root.hiddenTypes
    hot: Theme.code[1]
    line: Theme.code[8]
    nozzle: moment.atEnd && !moment.playing ? 0 : 1
    player: moment
    text: Theme.codeText
    travels: showsTravels ? 1 : 0

    Behavior on dimming {
      NumberAnimation {
        duration: Motion.slow
      }
    }
    Behavior on nozzle {
      NumberAnimation {
        duration: Motion.slow
      }
    }
    Behavior on travels {
      NumberAnimation {
        duration: Motion.normal
      }
    }
  }
  SceneControls {
    anchors.fill: parent
    camera: orbit
  }
  Rectangle {
    id: panel

    readonly property real most: root.height - 32

    border.color: Theme.line
    clip: true
    color: Theme.surface
    height: Math.min(most, facts.height + 28)
    opacity: root.gcode?.complete ? 1 : 0
    radius: 6
    visible: opacity > 0 && root.width > 760
    width: 292
    x: 16
    y: 16

    Behavior on opacity {
      NumberAnimation {
        duration: Motion.slow
      }
    }

    // Neither turns the model.
    MouseArea {
      acceptedButtons: Qt.AllButtons
      anchors.fill: parent

      onWheel: event => event.accepted = true
    }
    Column {
      id: facts

      spacing: 14
      width: parent.width - 28
      x: 14
      y: 14

      Details {
        labelWidth: 76
        rows: root.gcode?.details ?? []
        width: parent.width
      }
      Chips {
        options: root.gcode?.plates ?? []
        value: root.gcode?.plate ?? ""
        visible: options.length > 0
        width: parent.width

        onChosen: value => root.gcode.plate = value
      }
      Chips {
        options: root.gcode?.colorModes ?? []
        value: String(root.gcode?.colorMode ?? 0)
        width: parent.width

        onChosen: value => root.gcode.colorMode = Number(value)
      }
      Legend {
        legend: root.gcode?.legend ?? ({})
        visible: (root.gcode?.colorMode ?? 0) !== 0 && legend.low !== undefined
        width: parent.width
      }
      TypeList {
        hiddenTypes: root.hiddenTypes
        types: root.gcode?.types ?? []
        visible: (root.gcode?.colorMode ?? 0) === 0 && types.length > 0
        width: parent.width

        onToggled: type => root.hiddenTypes ^= 1 << type
      }
    }
  }
  LayerSlider {
    anchors.bottom: bar.top
    anchors.bottomMargin: 28
    anchors.right: parent.right
    anchors.rightMargin: 20
    anchors.top: parent.top
    anchors.topMargin: 28
    opacity: panel.opacity
    player: moment
    visible: opacity > 0 && count > 1
  }
  PrintBar {
    id: bar

    anchors.bottom: parent.bottom
    anchors.bottomMargin: 16
    anchors.left: panel.visible ? panel.right : parent.left
    anchors.leftMargin: 16
    anchors.right: parent.right
    anchors.rightMargin: 16
    camera: orbit
    opacity: panel.opacity
    player: moment
    travels: view.showsTravels
    visible: opacity > 0

    onTravelsToggled: view.showsTravels = !view.showsTravels
  }
}
