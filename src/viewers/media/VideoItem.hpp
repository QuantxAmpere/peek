#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QPointer>
#include <QQuickItem>

#include "viewers/media/Player.hpp"

namespace peek {

// Shows the picture of the player.
class VideoItem : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(peek::Player* player READ player WRITE setPlayer NOTIFY playerChanged)
  // Where the picture is, for those that are only the picture. mpv works it out itself.
  Q_PROPERTY(QRectF area READ area WRITE setArea NOTIFY areaChanged)

 public:
  explicit VideoItem(QQuickItem* parent = nullptr);

  Player* player() const { return player_; }

  void setPlayer(Player* player);

  QRectF area() const { return area_; }

  void setArea(const QRectF& area);

 Q_SIGNALS:
  void playerChanged();
  void areaChanged();

 protected:
  QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;
  void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

 private:
  void tellSize();

  QPointer<Player> player_;
  QRectF area_;
};

}  // namespace peek
