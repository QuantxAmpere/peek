#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QHash>
#include <QPointer>
#include <QQuickItem>
#include <QSet>
#include <memory>

#include "blocks/FlowSource.hpp"

namespace peek {

// Draws the part of a FlowLayout that is in view, however long it is.
class FlowItem : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(peek::FlowSource* source READ source WRITE setSource NOTIFY sourceChanged)
  Q_PROPERTY(double down MEMBER down_ WRITE setDown NOTIFY downChanged)  // how far it is scrolled
  Q_PROPERTY(double contentHeight READ contentHeight NOTIFY layoutChanged)

 public:
  explicit FlowItem(QQuickItem* parent = nullptr);

  FlowSource* source() const { return source_; }

  void setSource(FlowSource* source);
  void setDown(double down);

  double contentHeight() const { return layout_ ? layout_->height : 0; }

  // Where a link leads to, empty if there is none.
  Q_INVOKABLE QString linkAt(double x, double y) const;
  // Where a place is that has a name, -1 if there is none.
  Q_INVOKABLE double anchor(const QString& name) const;
  // Where the lines of text in view are, for the outline that turns into them.
  Q_INVOKABLE QList<QRectF> boxes() const;

 Q_SIGNALS:
  void sourceChanged();
  void downChanged();
  void layoutChanged();
  // There is a new layout. This is how far it has to be scrolled to show what was at the top.
  void moved(double down);

 protected:
  QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;
  void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

 private:
  class Node;

  void takeLayout();
  QSGNode* makeNode(Node& root, const FlowFragment& fragment);

  QPointer<FlowSource> source_;
  std::shared_ptr<const FlowLayout> layout_;
  int version_ = 0;  // changes with the layout
  double down_ = 0;
  QSet<QString> freshPictures_;
};

}  // namespace peek
