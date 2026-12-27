#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QColor>
#include <QElapsedTimer>
#include <QMatrix4x4>
#include <QPointer>
#include <QQuickItem>
#include <QTimer>
#include <map>
#include <memory>
#include <vector>

#include "blocks/TileCache.hpp"
#include "blocks/TilePlan.hpp"
#include "blocks/TileProvider.hpp"

namespace peek {

// Draws a TileSource at any zoom and angle. The graphics card scales what is there in every frame; tiles in
// the exact resolution are drawn in jobs and follow when the zoom stands still.
class TileSurface : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(peek::TileProvider* provider READ provider WRITE setProvider NOTIFY providerChanged)
  // The view; see TileView. In pixels of the screen, not of the interface.
  Q_PROPERTY(QPointF center MEMBER center_ WRITE setCenter NOTIFY viewChanged)
  Q_PROPERTY(double zoom MEMBER zoom_ WRITE setZoom NOTIFY viewChanged)
  Q_PROPERTY(double angle MEMBER angle_ WRITE setAngle NOTIFY viewChanged)
  // From 0 to 1: a blurred picture on top disappears.
  Q_PROPERTY(double reveal MEMBER reveal_ WRITE setReveal NOTIFY revealChanged)
  // What to do with red, green and blue of the content: a row for each, and what to add in the last column.
  Q_PROPERTY(QMatrix4x4 colors MEMBER colors_ WRITE setColors NOTIFY colorsChanged)
  // The two colors behind transparent content.
  Q_PROPERTY(QColor checkerLight MEMBER checkerLight_ WRITE setCheckerLight NOTIFY checkerChanged)
  Q_PROPERTY(QColor checkerDark MEMBER checkerDark_ WRITE setCheckerDark NOTIFY checkerChanged)
  // Sheets of paper, and the thin line around them.
  Q_PROPERTY(QColor paper MEMBER paper_ WRITE setPaper NOTIFY paperChanged)
  Q_PROPERTY(QColor paperEdge MEMBER paperEdge_ WRITE setPaperEdge NOTIFY paperChanged)
  // Whether everything visible is there in the resolution of the screen.
  Q_PROPERTY(bool sharp READ isSharp NOTIFY sharpChanged)
  // Whether there is nothing to show yet for a part that is visible.
  Q_PROPERTY(bool blank READ isBlank NOTIFY blankChanged)

 public:
  explicit TileSurface(QQuickItem* parent = nullptr);

  TileProvider* provider() const { return provider_; }

  void setProvider(TileProvider* provider);
  void setCenter(QPointF center);
  void setZoom(double zoom);
  void setAngle(double angle);
  void setReveal(double reveal);
  void setColors(const QMatrix4x4& colors);
  void setCheckerLight(const QColor& color);
  void setCheckerDark(const QColor& color);
  void setPaper(const QColor& color);
  void setPaperEdge(const QColor& color);

  bool isSharp() const { return isSharp_; }

  bool isBlank() const { return isBlank_; }

 Q_SIGNALS:
  void providerChanged();
  void viewChanged();
  void revealChanged();
  void colorsChanged();
  void checkerChanged();
  void paperChanged();
  void sharpChanged();
  void blankChanged();

 protected:
  void updatePolish() override;
  QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;
  void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
  void itemChange(ItemChange change, const ItemChangeData& data) override;

 private:
  using Tile = TileCache::Tile;

  class Painter;

  TileView view() const;
  void sourceChanged();
  void layoutChanged();
  void readParts();
  void viewMoved();
  void settle();
  void plan();
  void planPreviews();
  void runJobs();
  void render(const TileKey& key, QRect pixels, TileCache& cache, std::map<TileKey, Job>& running);
  void collectDrawn();
  // Whether the small picture of a part is still missing.
  bool hasNoPicture(int part) const;
  void setSharp(bool sharp);
  void setBlank(bool blank);
  // Whether the overview of a part has the resolution of the screen already.
  bool isOverviewSharp(int part) const;

  QPointer<TileProvider> provider_;
  std::shared_ptr<const TileSource> source_;
  std::vector<TilePart> parts_;
  int generation_ = 0;

  QPointF center_;
  double zoom_ = 1;
  double angle_ = 0;
  double reveal_ = 1;
  QMatrix4x4 colors_;
  QColor checkerLight_ = Qt::white;
  QColor checkerDark_ = Qt::lightGray;

  QColor paper_ = Qt::white;
  QColor paperEdge_ = Qt::transparent;

  QTimer settleTimer_;  // runs while the zoom changes
  QTimer restTimer_;    // runs while the view moves too fast for sharp tiles
  QElapsedTimer sincePlan_;
  QPointF plannedCenter_;
  QPointF direction_;
  bool isRushing_ = false;

  double sharpScale_ = 0;
  TilePlan plan_;
  TileCache cache_;
  std::map<TileKey, Job> running_;
  PartPlan partPlan_;
  std::vector<TileKey> previewPlan_;  // the small pictures of whole parts, the most urgent first
  std::size_t visiblePreviews_ = 0;   // that many of them, from the start, are visible
  TileCache previews_;
  std::map<TileKey, Job> runningPreviews_;

  std::vector<TileKey> drawn_;  // from bottom to top
  bool isSharp_ = false;
  bool isBlank_ = false;
};

}  // namespace peek
