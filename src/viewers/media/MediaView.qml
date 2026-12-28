import QtQuick
import Peek.Blocks
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Media

// Plays a video, or something to listen to.
Viewer {
  id: root

  readonly property bool listens: (media?.ready ?? false) && !(media.picture.width > 0)
  readonly property MediaDocument media: document as MediaDocument
  readonly property point middle: Qt.point(pan.view.width / 2, pan.view.height / 2)
  readonly property Player player: media?.player ?? null
  property real position: 0
  readonly property real ratio: Screen.devicePixelRatio
  readonly property bool showsWaveform: Settings.videoWaveform && (media?.audible ?? false) && !listens

  function act(name: string, pressed: bool, held: bool) {
    if (!pressed || !player)
      return;
    const steps = {
      "left": -5,
      "right": 5,
      "up": 60,
      "down": -60
    };
    if (name in steps) {
      player.scrubBy(steps[name]);
      bar.wake();
      return;
    }
    switch (name) {
    case "play":
      if (!held)
        player.toggle();
      break;
    case "mute":
      if (!held)
        player.muted = !player.muted;
      bar.wake();
      break;
    case "louder":
      player.volume = Math.min(100, player.volume + 5);
      bar.wake();
      break;
    case "quieter":
      player.volume = Math.max(0, player.volume - 5);
      bar.wake();
      break;
    case "waveform":
      if (!held && !listens)
        toggleWaveform();
      break;
    case "zoomIn":
      pan.zoomBy(1.1, middle);
      break;
    case "zoomOut":
      pan.zoomBy(1 / 1.1, middle);
      break;
    case "zoomReset":
      pan.fit();
      break;
    }
  }
  // Also for the next file: `showsWaveform` does not change if both have one.
  function loadWaveform() {
    if (showsWaveform)
      media?.wantWaveform();
  }
  function replay() {
    card.replay();
    bar.replay();
    fading.restart();
  }
  function toggleWaveform() {
    Settings.videoWaveform = !Settings.videoWaveform;
    bar.wake();
  }

  // Tells mpv which part of the picture to draw, and how large.
  function updateView() {
    const size = pan.content;
    if (!player || size.width <= 0 || pan.view.width <= 0)
      return;
    const fitting = Math.min(pan.view.width / size.width, pan.view.height / size.height);
    player.setView(pan.zoom / fitting, 0.5 - pan.center.x / size.width, 0.5 - pan.center.y / size.height);
  }

  // The place in seconds.
  scrollX: position
  zoom: pan.zoom

  onDocumentChanged: {
    pan.reset();
    position = player?.position() ?? 0;
  }
  onMediaChanged: loadWaveform()
  onPlayerChanged: player?.setBackground(Theme.background)
  onShowsWaveformChanged: loadWaveform()

  Connections {
    function onChanged() {
      root.player?.setBackground(Theme.background);
    }

    target: Theme
  }
  Connections {
    function onMoved() {
      root.position = root.player.position();
    }

    target: root.player
  }
  FrameAnimation {
    running: (root.player?.playing ?? false) && !root.player.scrubbing && (root.listens || bar.visible)

    onTriggered: root.position = root.player.position()
  }
  ZoomPan {
    id: pan

    animated: Motion.enabled
    content: root.media?.picture ?? Qt.size(0, 0)
    item: root
    // Small ones may be as large as the window.
    largestFit: 64
    view: Qt.size(root.width * root.ratio, root.height * root.ratio)

    onCenterChanged: root.updateView()
    onContentChanged: root.updateView()
    onViewChanged: root.updateView()
    onZoomChanged: root.updateView()
  }

  // Where the picture is going to be.
  Rectangle {
    anchors.centerIn: parent
    border.color: Theme.line
    color: "transparent"
    height: pan.content.height * pan.zoom / root.ratio
    visible: pan.content.width > 0 && picture.opacity < 1
    width: pan.content.width * pan.zoom / root.ratio
  }
  Item {
    id: picture

    // Of what is there.
    property real faded: 1
    property real shown: there ? 1 : 0
    readonly property bool there: root.media !== null && (root.media.ready || root.media.firstShown)

    anchors.fill: parent
    opacity: shown * faded
    visible: opacity > 0 && !root.listens

    NumberAnimation on faded {
      id: fading

      duration: Motion.normal
      easing: Motion.curve
      from: 0
      running: false
      to: 1
    }
    Behavior on shown {
      enabled: picture.there

      NumberAnimation {
        duration: Motion.normal
        easing: Motion.curve
      }
    }

    VideoItem {
      anchors.fill: parent
      area: Qt.rect(first.x, first.y, first.width, first.height)
      player: root.player
    }
    PictureItem {
      id: first

      height: pan.content.height * pan.zoom / root.ratio
      image: root.media?.first
      visible: root.media?.firstShown ?? false
      width: pan.content.width * pan.zoom / root.ratio
      x: root.width / 2 - pan.center.x * pan.zoom / root.ratio
      y: root.height / 2 - pan.center.y * pan.zoom / root.ratio
    }
  }
  AudioCard {
    id: card

    anchors.fill: parent
    media: root.media
    position: root.position
    visible: root.listens
  }
  HoverHandler {
    cursorShape: root.listens || bar.shown ? Qt.ArrowCursor : Qt.BlankCursor

    onPointChanged: bar.wake()
  }
  DragHandler {
    property point last

    enabled: !root.listens
    target: null

    onActiveChanged: {
      last = Qt.point(0, 0);
      if (!active)
        pan.letGo(Qt.point(centroid.velocity.x * root.ratio, centroid.velocity.y * root.ratio));
    }
    onActiveTranslationChanged: {
      if (!active)
        return;
      pan.dragBy(Qt.point((activeTranslation.x - last.x) * root.ratio, (activeTranslation.y - last.y) * root.ratio));
      last = Qt.point(activeTranslation.x, activeTranslation.y);
    }
  }
  TapHandler {
    enabled: !root.listens

    onTapped: root.player?.toggle()
  }
  MouseArea {
    acceptedButtons: Qt.NoButton
    anchors.fill: parent

    onWheel: event => {
      const steps = event.pixelDelta.y !== 0 ? event.pixelDelta.y / 40 : event.angleDelta.y / 120;
      if (event.modifiers & Qt.ControlModifier) {
        pan.zoomBy(Math.pow(1.1, steps), Qt.point(event.x * root.ratio, event.y * root.ratio));
        return;
      }
      if (!root.player)
        return;
      // Down and to the right go on, as everywhere else. Touchpads say how many pixels.
      const pixels = Math.abs(event.pixelDelta.x) > Math.abs(event.pixelDelta.y) ? event.pixelDelta.x : event.pixelDelta.y;
      const seconds = pixels !== 0 ? pixels / 40 : (event.angleDelta.y || event.angleDelta.x) / 120 * 2;
      root.player.scrubBy(-seconds);
      bar.wake();
    }
  }
  ControlBar {
    id: bar

    media: root.media
    position: root.position
    stays: root.listens
    visible: opacity > 0 && root.media !== null && root.media.errorText === "" && (root.media.ready || root.media.picture.width > 0)
    waveform: root.showsWaveform
    waveformOffered: !root.listens && (root.media?.audible ?? false)

    onWaveformToggled: root.toggleWaveform()
  }
}
