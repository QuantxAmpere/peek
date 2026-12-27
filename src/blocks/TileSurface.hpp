#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QColor>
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
  // The two colors behind transparent content.
  Q_PROPERTY(QColor checkerLight MEMBER checkerLight_ WRITE setCheckerLight NOTIFY checkerChanged)
  Q_PROPERTY(QColor checkerDark MEMBER checkerDark_ WRITE setCheckerDark NOTIFY checkerChanged)
  // Whether everything visible is there in the resolution of the screen.
  Q_PROPERTY(bool sharp READ isSharp NOTIFY sharpChanged)

 public:
  explicit TileSurface(QQuickItem* parent = nullptr);

  TileProvider* provider() const { return provider_; }

  void setProvider(TileProvider* provider);
  void setCenter(QPointF center);
  void setZoom(double zoom);
  void setAngle(double angle);
  void setReveal(double reveal);
  void setCheckerLight(const QColor& color);
  void setCheckerDark(const QColor& color);

  bool isSharp() const { return isSharp_; }

 Q_SIGNALS:
  void providerChanged();
  void viewChanged();
  void revealChanged();
  void checkerChanged();
  void sharpChanged();

 protected:
  void updatePolish() override;
  QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;
  void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
  void itemChange(ItemChange change, const ItemChangeData& data) override;

 private:
  class Node;

  TileView view() const;
  void sourceChanged();
  void viewMoved();
  void settle();
  void runJobs();
  void collectDrawn();
  void setSharp(bool sharp);

  QPointer<TileProvider> provider_;
  std::shared_ptr<const TileSource> source_;
  std::vector<TilePart> parts_;
  int generation_ = 0;

  QPointF center_;
  double zoom_ = 1;
  double angle_ = 0;
  double reveal_ = 1;
  QColor checkerLight_ = Qt::white;
  QColor checkerDark_ = Qt::lightGray;

  QTimer settleTimer_;  // runs while the zoom changes
  QPointF plannedCenter_;
  double sharpScale_ = 0;
  TilePlan plan_;
  TileCache cache_;
  std::map<TileKey, Job> running_;
  std::vector<TileKey> drawn_;  // from bottom to top
  bool isSharp_ = false;
};

}  // namespace peek
