#pragma once

#include <QImage>
#include <QPointF>
#include <QRect>
#include <QSizeF>
#include <stop_token>

namespace peek {

// Something large that is drawn in small pieces: an image, a drawing, the pages of a document. Its parts have
// a size and a place in units, which are pixels at 100 %. Never changes, so that several threads can use it.
class TileSource {
 public:
  TileSource() = default;
  virtual ~TileSource() = default;
  Q_DISABLE_COPY_MOVE(TileSource)

  virtual int partCount() const { return 1; }

  virtual QSizeF partSize(int part) const = 0;

  virtual QPointF partPosition(int /*part*/) const { return {}; }

  // The scale to draw tiles in if they are shown at `zoom`: not more than there is to see. 0 if there are no
  // tiles.
  virtual double sharpScale(double zoom) const = 0;

  // Whether something may shine through. Then no two layers are drawn on top of each other.
  virtual bool hasAlpha() const { return false; }

  // Whether parts of it are still missing, which is something else than transparent. Nothing is drawn in jobs
  // until the finished one is there.
  virtual bool isUnfinished() const { return false; }

  // Whether single pixels should be seen when they are large.
  virtual bool isPixels() const { return false; }

  // Whether the parts are sheets that are seen before anything is on them.
  virtual bool isPaper() const { return false; }

  // The scale of a small picture of a whole part, which is drawn in a job if there is no overview(). 0 for
  // none.
  virtual double previewScale(int /*part*/) const { return 0; }

  // The whole part as a picture that is in memory already, and its scale. This is what the first frame shows.
  virtual QImage overview(int part) const = 0;
  virtual double overviewScale(int part) const = 0;

  // Draws a piece of a part: `pixels` counts in the part enlarged by `scale`. Called on worker threads.
  virtual QImage render(int part, double scale, QRect pixels, const std::stop_token& stop) const = 0;
};

}  // namespace peek
