# Building blocks

What more than one viewer needs, in `src/blocks/`. Build each one with its first user.

## TileSurface

Draws something large and zoomable out of small textures: PDF pages, images, SVG.

```cpp
struct TileKey { int part; int level; int x; int y; };       // part = page; level = index into the scales in use

class TileSource {                                           // called on worker threads, several at a time
 public:
  virtual int partCount() const = 0;
  virtual QSizeF partSize(int part) const = 0;               // in points or pixels, at 100 %
  virtual QImage render(int part, double scale, QRect pixels, std::stop_token stop) = 0;
};

class TileSurface : public QQuickItem;                       // source, content position, zoom, colorMatrix
```

- Tiles are 512x512 device pixels, aligned to whole device pixels when the view stands still.
- Two layers. **Low:** each part as a whole, at most 512 pixels wide, for everything within 8 screens. **Sharp:** tiles in
  exactly the resolution of the screen, for the visible area plus 1.5 screens in the direction of movement and 0.5 behind.
- Drawing: sharp tile if there is one, else the best tile of another zoom level, else low, else the outline.
- While zooming, existing tiles are scaled by the GPU. 80 ms after the zoom stands still, the sharp layer is drawn again.
  Old tiles stay until the new ones are there; a tile is swapped without a fade, because a fade looks blurry.
- Order of the work, decided again on every scroll: visible low, visible sharp by distance from the middle, ahead low, ahead
  sharp, behind. What has left the range is cancelled.
- Memory: 384 MB of textures for sharp tiles, 64 MB for low, least recently seen goes first.
- One `QSGMaterial` for all tiles, with a color matrix and opacity as uniforms. Image filters use it.
- Unit tests: which tiles for which view, the order, the memory limit, no seams between tiles.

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

Draws laid-out text of any length: code, Markdown, drafts of documents.

```cpp
struct Fragment { double y; double height; std::variant<TextLine, Box, Picture, Rule> what; };  // sorted by y
struct FlowLayout { std::vector<Fragment> fragments; double height; std::vector<LinkArea> links; };
```

A job makes a `FlowLayout` for a width; `FlowItem` draws the fragments in view. `TextLine` holds a `QTextLayout` that the job
has finished; `FlowItem` turns it into a `QSGTextNode` (`QQuickWindow::createTextNode()`), keeps the nodes of two screens
around the view, and creates at most 60 per frame.

When the width changes, the old layout stays until the new one is there, and the text at the top edge stays where it is.

## Rows

`RowsModel` (a `QAbstractListModel`) shows a tree as the flat list of its open rows: depth, name, value, kind, whether it can
be opened. Used by JSON, archives and folders. `RowsView.qml` is a `ListView` with fixed row height (28) and `reuseItems`.
Sources implement `childCount(node)` and `child(node, i)`; nothing is created for closed nodes, so a million entries are fine.

## Table

`TableSource` (rows, columns, cell text, alignment, header) and `DataTable.qml`, a `TableView` with fixed row height, sticky
header and row numbers, stripes, and column widths from the first 200 rows (between 60 and 420, can be dragged). Numbers are
right-aligned when 90 % of the first 200 values of a column are numbers. Used by CSV and spreadsheets.

## MeshItem

A `QQuickRhiItem` for triangles, lines and points, with camera, light and picking of the point under the pointer; see
[viewers-3d.md](viewers-3d.md). Needs `Qt6::GuiPrivate` for `rhi/qrhi.h`. Shaders are compiled with `qt_add_shaders`.
