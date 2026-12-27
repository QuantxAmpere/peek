# Building blocks

What more than one viewer needs, in `src/blocks/`. Build each one with its first user.

## TileSurface

Draws something large and zoomable out of small textures: PDF pages, images, SVG.

```cpp
struct TileKey { int generation; int part; double scale; int x; int y; };  // part = page; generation counts the sources

class TileSource {                                           // never changes; render() is called on several threads
 public:
  virtual int partCount() const;
  virtual QSizeF partSize(int part) const = 0;               // in points or pixels, at 100 %
  virtual QPointF partPosition(int part) const;
  virtual double sharpScale(double zoom) const = 0;          // at most 1 for images: they have no more pixels
  virtual QImage overview(int part) const = 0;               // the whole part, in memory already; may be null
  virtual double previewScale(int part) const;               // else a small picture is drawn in a job, in this scale
  virtual QImage render(int part, double scale, QRect pixels, const std::stop_token& stop) const = 0;
};

class TileProvider : public QObject;                         // belongs to the document; its source gets replaced by better ones
class TileSurface : public QQuickItem;                       // provider, center, zoom, angle, reveal
```

- Tiles are 512x512 device pixels, aligned to whole device pixels when the view stands still, and have one more pixel on every
  side, so that no seams show when they are enlarged.
- Two layers. **Overview:** the whole part, for images at most 2048 pixels large. It is in the first frame. Pages have
  **previews** instead, small pictures of 150 000 pixels that are drawn in jobs for everything within 8 screens (64 MB).
  **Sharp:** tiles in exactly the resolution of the screen, for the visible area plus 1.5 screens in the direction of movement
  and 0.5 behind.
- Every part begins on a whole pixel of the screen, or its text would be blurred. Coordinates on the graphics card count from a
  place near the view: far down in a long document, floats are too coarse.
- `colors` is a matrix that the graphics card applies to every pixel (`TileMaterial`), for the edit panel of images. Without one,
  tiles are plain image nodes.
- Drawing: only the sharp tiles if all that are visible are there. Else the overview, tiles of other zoom levels and the sharp
  ones that are there, on top of each other. Transparent content shows one layer only, or it would be too dark.
- While zooming, existing tiles are scaled by the GPU. 40 ms after the zoom stands still, the sharp layer is drawn again.
  Old tiles stay until the new ones are there; a tile is swapped without a fade, because a fade looks blurry.
- Order of the work, decided again on every scroll: previews of visible parts, their tiles from the middle outward, the other
  previews, tiles ahead, tiles behind. Above 3 screens per second, all previews come before any tile. A part gets tiles only once
  it has its preview: all threads working on one heavy page would delay the first picture of it. Only as many jobs as there are
  threads are handed to the `JobPool`, the rest waits in the plan. What has left the range is cancelled.
- A finished tile starts the next job at once and does not wait for a frame.
- Qt uploads a texture when it is drawn for the first time. So tiles that are ahead are drawn once outside of the window, or
  they would all be uploaded in the frame in which they come into view.
- Memory: 384 MB for sharp tiles, least recently seen goes first. Uploads: 4 MB per frame, which takes 1 to 2 ms.
- Unit tests: which tiles for which view, the order, the memory limit, no seams between tiles.

Still missing: one `QSGMaterial` for all tiles with a color matrix (image filters, milestone 10). Until then `QSGImageNode`
does the drawing.

## Outline

The boxes that stand for content that is not there yet: a list of rectangles, drawn by one shader with fill, thin edge, a
light that moves over them, and their leaving one after the other.

## ZoomPan

The physics of looking at one flat thing, an image for example: zoom at a point, pan, turn, and fitting into the window. Like
the `Scroller` driven by the frame clock. All lengths are pixels of the screen, so 100 % is one pixel for each pixel.

## Scroller

The physics for everything that scrolls. A `QObject` driven by the window's frame clock, with position, velocity and limits;
it runs only while it moves.

- Wheel with steps: each step adds 3 lines or 90 pixels to a target; the position approaches it with
  `position += (target - position) * (1 - exp(-dt / 45 ms))`. Turning fast adds up.
- Touchpad (`pixelDelta`): follows exactly. After the fingers lift (`Qt::ScrollEnd`), it glides on with the last velocity and
  slows down with a time constant of 325 ms.
- Held key: speeds up within 120 ms to 1800 px/s, stops within 80 ms after letting go. A short press moves 60 pixels.
- Page Up / Down: 90 % of the height, `ctrl` + `u` / `d` half, both in `normal`. Home and End jump when it is further than
  five screens.
- At the ends it stops without bouncing. The scroll bar shows while moving, can be dragged, and is 10 pixels wide to grab.

Zoom about a point: the content under the pointer stays there. Zoom steps are 1.1 per wheel step, animated the same way.

## FlowItem

Draws documents of text, boxes and pictures of any length: Markdown, drafts of documents.

```cpp
struct FlowFragment { QRectF area; std::variant<FlowText, FlowBox, FlowPicture> what; };  // later ones are on top
struct FlowLayout { std::vector<FlowFragment> fragments; std::vector<FlowLink> links; double height; … };
```

A job makes a `FlowLayout` for a width; a `FlowSource` hands it over and loads pictures. `FlowText` holds a `QTextLayout` that
the job has finished; `FlowItem` turns it into a `QSGTextNode` (`QQuickWindow::createTextNode()`) and keeps the nodes of one
screen around the view. What is seen is there at once, the rest is made a few per frame.

When the width changes, the old layout stays until the new one is there, and the text at the top edge stays where it is.

## Rows

Everything with rows of the same height: lines of code, JSON, tables, archives, folders. A `RowProvider` says how many there
are and what is in one (`pieces()`: texts with a place, a style and maybe a width); `RowsItem` draws those in view, so a
hundred million rows cost as much as a hundred. `RowsView.qml` adds scrolling, zoom, row numbers, a header, clicks and the
reveal. `ListView` and `TableView` are not used: they know places only as floats in one item, which breaks after some
hundred thousand rows, and need an item per cell.

`EntriesView` with `EntryRows` in `src/ui/` is for files and folders, as a list or a tree: arrow, icon, name, and columns on the
right. A row can hold pictures (`RowPiece::picture`), which share their textures.

## Table

`TableContent` (a `RowProvider`: titles, cells, alignment) and `TableView.qml`: header, row numbers, stripes, and column widths
from the first 200 rows (between 40 and 420, can be dragged). Numbers are right-aligned when 90 % of the first 200 values of a
column are numbers. Cells that do not fit show in full with a click. Used by CSV and spreadsheets.

## MeshItem

A `QQuickRhiItem` for triangles, lines and points, with camera, light and picking of the point under the pointer; see
[viewers-3d.md](viewers-3d.md). Needs `Qt6::GuiPrivate` for `rhi/qrhi.h`. Shaders are compiled with `qt_add_shaders`.
