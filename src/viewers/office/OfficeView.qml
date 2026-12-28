import QtQuick
import Peek.Theme
import Peek.Ui
import Peek.Viewers.Office
import Peek.Viewers.Pdf

// The pages that LibreOffice makes of a document, and until they are there the draft on top of them.
Viewer {
  id: root

  readonly property PdfView current: settled ? pages : draft
  readonly property OfficeDocument office: document as OfficeDocument
  // The real pages can be seen.
  property bool settled: false

  function act(name: string, pressed: bool, held: bool) {
    current.act(name, pressed, held);
  }
  function replay() {
    if (settled)
      pages.replay();
  }
  function settle() {
    // Not `office`: that may still be the one before.
    const now = document as OfficeDocument;
    if (settled || !now?.pdf || (now.draft && pages.blank))
      return;
    settled = true;
    if (now.draft)
      leave.restart();
  }

  scrollX: current.scrollX
  scrollY: current.scrollY
  zoom: current.zoom

  onDocumentChanged: {
    leave.stop();
    settled = false;
    settle();
  }

  Connections {
    function onPdfChanged() {
      root.settle();
    }

    target: root.office
  }
  PdfView {
    id: pages

    document: root.office?.pdf ?? null
    enabled: root.settled

    onBlankChanged: root.settle()
  }
  PdfView {
    id: draft

    document: root.office?.draft ?? null
    enabled: !root.settled
    visible: !root.settled || leave.running
  }
  NumberAnimation {
    id: leave

    duration: Motion.slow
    easing: Motion.curve
    from: 1
    property: "opacity"
    target: draft
    to: 0

    onStopped: {
      root.office?.dropDraft();
      draft.opacity = 1;
    }
  }
  Waiting {
    anchors.margins: 12
    anchors.right: parent.right
    anchors.top: parent.top
    text: "Draft: LibreOffice is preparing the pages"
    waiting: root.office !== null && !root.settled
  }
}
