#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QQuickItem>
#include <QSizeF>

#include "blocks/FrameClock.hpp"
#include "blocks/Scroller.hpp"
#include "viewers/pdf/PageLayout.hpp"
#include "viewers/pdf/PagePlace.hpp"
#include "viewers/pdf/PdfDocument.hpp"

namespace peek {

// Moves through the pages of a document: scrolling, zooming at a point, going to a page. Keeps the place when
// the window or the sizes of the pages change. All lengths are pixels of the screen, places on pages are
// points.
class PageNavigator : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QQuickItem* item READ item WRITE setItem NOTIFY itemChanged)  // whose frames drive it
  Q_PROPERTY(peek::PdfDocument* document READ document WRITE setDocument NOTIFY documentChanged)
  Q_PROPERTY(QSizeF view READ view WRITE setView NOTIFY viewChanged)
  Q_PROPERTY(double ratio READ ratio WRITE setRatio NOTIFY viewChanged)  // pixels per pixel of the interface
  Q_PROPERTY(bool animated MEMBER isAnimated_ NOTIFY viewChanged)
  Q_PROPERTY(peek::Scroller* vertical READ vertical CONSTANT)
  Q_PROPERTY(peek::Scroller* horizontal READ horizontal CONSTANT)
  Q_PROPERTY(QPointF center READ center NOTIFY moved)
  Q_PROPERTY(double zoom READ zoom NOTIFY moved)        // pixels per point
  Q_PROPERTY(double percent READ percent NOTIFY moved)  // 100 is the size on paper
  Q_PROPERTY(bool fitsWidth READ fitsWidth NOTIFY moved)

 public:
  static constexpr double kSmallest = 0.1;
  static constexpr double kLargest = 8;

  explicit PageNavigator(QObject* parent = nullptr);

  QQuickItem* item() const { return clock_.item(); }

  void setItem(QQuickItem* item);

  PdfDocument* document() const { return document_; }

  void setDocument(PdfDocument* document);

  QSizeF view() const { return view_; }

  void setView(QSizeF size);

  double ratio() const { return ratio_; }

  void setRatio(double ratio);

  Scroller* vertical() { return &vertical_; }

  Scroller* horizontal() { return &horizontal_; }

  QPointF center() const;

  double zoom() const { return zoom_; }

  double percent() const { return 100 * zoom_ / unit(); }

  bool fitsWidth() const { return fit_ == Fit::kWidth; }

  // `at` is a place in the view, which stays where it is.
  Q_INVOKABLE void zoomBy(double factor, QPointF at);
  Q_INVOKABLE void fitWidth();
  // Changes between the whole page at a place and the full width.
  Q_INVOKABLE void toggleWhole(QPointF at);
  Q_INVOKABLE void goTo(int page, double top);
  Q_INVOKABLE void dragBy(QPointF distance);
  Q_INVOKABLE void letGo(QPointF velocity);  // pixels per second
  // A key; see Viewer.qml.
  Q_INVOKABLE void act(const QString& name, bool pressed, bool held);
  // The place of the content that is seen at a place of the view.
  Q_INVOKABLE QPointF contentAt(QPointF at) const;

  PagePlace place() const;

  void advance(double seconds);

 Q_SIGNALS:
  void itemChanged();
  void documentChanged();
  void viewChanged();
  void moved();

 private:
  enum class Fit : std::uint8_t { kFree, kWidth, kPage };

  double unit() const { return ratio_ * 96 / 72; }

  int currentPage() const;
  double fitZoom(Fit fit, int page) const;
  void readLayout();
  void applyPlace(const PagePlace& place);
  // Changes the zoom at once, with the place at `anchor_` staying where it is.
  void applyZoom(double zoom);
  void zoomTo(double zoom, QPointF at);
  // Animates to a zoom at which the upper edge of the view is at `position`.
  void zoomToPosition(double zoom, double position);
  double wholePagePosition(int page, double zoom) const;
  void turnPage(int direction);
  void hasMoved();

  FrameClock clock_;
  Scroller vertical_;
  Scroller horizontal_;
  QPointer<PdfDocument> document_;
  PageLayout layout_;
  QSizeF view_;
  double ratio_ = 1;
  bool isAnimated_ = true;
  bool isPlaced_ = false;    // whether the document's place was used
  bool isChanging_ = false;  // while several values change at once

  Fit fit_ = Fit::kWidth;
  double zoom_ = 1;
  double zoomTarget_ = 1;
  QPointF anchor_;  // in the view
};

}  // namespace peek
