pragma ComponentBehavior: Bound

import QtQuick
import Peek.Blocks
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Font

// A font: on the left two large letters and what is known about it, on the right a sentence in several sizes and all glyphs.
Viewer {
  id: root

  readonly property FontDocument font: document as FontDocument
  // What the pointer is on: {glyph, code, name}.
  readonly property var pointed: pointer.found

  function act(name: string, pressed: bool, held: bool) {
    switch (name) {
    case "zoomIn":
      if (pressed)
        resize(zoom * 1.1);
      return;
    case "zoomOut":
      if (pressed)
        resize(zoom / 1.1);
      return;
    case "zoomReset":
      if (pressed)
        resize(1);
      return;
    }
    samples.act(name, pressed, held);
  }
  function replay() {
    if (document && Motion.enabled)
      reveal.restart();
  }
  function resize(to: real) {
    zoom = Math.max(0.5, Math.min(4, to));
  }

  scrollY: samples.scroller.position

  onDocumentChanged: {
    zoom = 1;
    sentence.focus = false;
    if (!document)
      return;
    facts.scroller.jumpTo(0);
    samples.scroller.jumpTo(0);
    if (Motion.enabled)
      reveal.restart();
  }

  ScrollArea {
    id: facts

    anchors.bottom: parent.bottom
    anchors.left: parent.left
    anchors.top: parent.top
    contentHeight: column.height + 56
    width: Math.round(Math.min(460, root.width * 0.45))

    Column {
      id: column

      spacing: 28
      width: parent.width - 56
      x: 28
      y: 12

      Item {
        height: 240
        width: parent.width

        FontText {
          id: large

          color: Theme.text
          font: root.font
          glyph: root.pointed?.glyph ?? -1
          opacity: outline.progress
          size: 160
          text: root.font?.letters ?? ""
          width: parent.width
        }
        LetterOutline {
          id: outline

          anchors.fill: parent
          color: Theme.accent
          font: root.font
          size: 160
          text: large.text

          NumberAnimation on progress {
            id: reveal

            duration: Motion.reveal
            easing: Motion.curve
            from: 0
            running: false
            to: 1
          }
        }
      }
      Column {
        spacing: 4
        width: parent.width

        Label {
          font.pixelSize: 22
          font.weight: Font.DemiBold
          maximumLineCount: 2
          text: root.pointed ? root.pointed.code : root.font?.family ?? ""
          width: parent.width
          wrapMode: Text.Wrap
        }
        Label {
          color: Theme.textDim
          text: (root.pointed ? root.pointed.name : root.document?.name) ?? ""
          width: parent.width
        }
      }
      Chips {
        options: root.font?.faces ?? []
        value: root.font?.face ?? ""
        visible: options.length > 0
        width: parent.width

        onChosen: value => root.font.face = value
      }
      Chips {
        options: root.font?.instances ?? []
        value: root.font?.instance ?? ""
        visible: options.length > 0
        width: parent.width

        onChosen: value => root.font.instance = value
      }
      Column {
        spacing: 8
        visible: axes.count > 0
        width: parent.width

        Repeater {
          id: axes

          model: root.font?.axes ?? []

          Item {
            id: axis

            required property int index
            required property var modelData
            readonly property real place: root.font?.places[index] ?? modelData.usual

            height: 42
            width: column.width

            Label {
              text: axis.modelData.name
            }
            Label {
              anchors.right: parent.right
              color: Theme.textDim
              text: Math.round(axis.place * 100) / 100
            }
            Slider {
              anchors.bottom: parent.bottom
              from: axis.modelData.least
              to: axis.modelData.most
              usual: axis.modelData.usual
              value: axis.place
              width: parent.width

              onMoved: value => root.font.setPlace(axis.index, value)
            }
          }
        }
      }
      Details {
        rows: root.font?.details ?? []
        width: parent.width
      }
    }
  }
  Rectangle {
    id: edge

    anchors.bottom: parent.bottom
    anchors.left: facts.right
    anchors.top: parent.top
    color: Theme.line
    width: 1
  }
  Item {
    id: right

    // Whole cells, with the rest on both sides.
    readonly property real cell: Math.round(56 * root.zoom)
    readonly property int columns: Math.max(1, Math.floor((width - 56) / cell))

    anchors.bottom: parent.bottom
    anchors.left: edge.right
    anchors.right: parent.right
    anchors.top: parent.top
    clip: true

    Binding {
      property: "columns"
      target: root.font?.glyphs ?? null
      value: right.columns
      when: root.font !== null && right.width > 0
    }
    RowsItem {
      id: grid

      anchors.fill: parent
      anchors.leftMargin: 28
      down: samples.scroller.position - lines.height - 48
      fontSize: 13 * right.cell / 56
      rowHeight: right.cell
      rows: root.font?.glyphs ?? null
    }
    Rectangle {
      border.color: Theme.accent
      color: "transparent"
      height: right.cell
      radius: 6
      visible: root.pointed !== null
      width: right.cell
      x: grid.x + pointer.across * right.cell
      y: pointer.down * right.cell - grid.down
    }
    ScrollArea {
      id: samples

      anchors.fill: parent
      contentHeight: lines.height + 48 + (root.font?.glyphs.count ?? 0) * right.cell + 28

      Column {
        id: lines

        width: parent.width - 56
        x: 28
        y: 24

        // Looks like the smallest line of the samples, which it is.
        TextInput {
          id: sentence

          clip: true
          color: Theme.textDim
          font.family: Theme.fontUi.family
          font.pixelSize: 13
          height: 28
          selectByMouse: true
          selectedTextColor: Theme.onAccent
          selectionColor: Theme.accent
          width: parent.width

          Binding on text {
            value: root.font?.sample ?? ""
          }

          onAccepted: focus = false
          onTextEdited: root.font.sample = text

          HoverHandler {
            cursorShape: Qt.IBeamCursor
          }
        }
        Repeater {
          model: [12, 16, 24, 36, 48, 72]

          FontText {
            required property int modelData

            color: Theme.text
            font: root.font
            height: implicitHeight
            size: modelData
            text: root.font?.sample ?? ""
            width: lines.width

            TapHandler {
              onTapped: sentence.forceActiveFocus()
            }
          }
        }
      }
    }
    HoverHandler {
      id: pointer

      readonly property int across: Math.floor((point.position.x - grid.x) / right.cell)
      readonly property int down: Math.floor((point.position.y + grid.down) / right.cell)
      readonly property var found: {
        const what = hovered && root.font ? root.font.glyphs.at(pointer.down, pointer.across) : {};
        return what.code ? what : null;
      }
    }
  }
}
