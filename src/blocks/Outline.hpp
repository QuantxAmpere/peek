#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QColor>
#include <QList>
#include <QQuickItem>
#include <QRectF>

namespace peek {

// The boxes that stand for content which is not there yet. They are drawn at once by one shader, however many
// there are: a fill, a thin edge, a light that moves over them while something is loading, and their leaving.
class Outline : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QList<QRectF> boxes MEMBER boxes_ WRITE setBoxes NOTIFY boxesChanged)
  Q_PROPERTY(QColor fill MEMBER fill_ WRITE setFill NOTIFY lookChanged)
  Q_PROPERTY(QColor edge MEMBER edge_ WRITE setEdge NOTIFY lookChanged)
  // From 0 to 1, again and again: where the light is. Negative without one.
  Q_PROPERTY(double sheen MEMBER sheen_ WRITE setSheen NOTIFY lookChanged)
  // From 0 to 1: the boxes leave, in their order.
  Q_PROPERTY(double progress MEMBER progress_ WRITE setProgress NOTIFY lookChanged)

 public:
  explicit Outline(QQuickItem* parent = nullptr);

  void setBoxes(const QList<QRectF>& boxes);
  void setFill(const QColor& color);
  void setEdge(const QColor& color);
  void setSheen(double sheen);
  void setProgress(double progress);

 Q_SIGNALS:
  void boxesChanged();
  void lookChanged();

 protected:
  QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;

 private:
  QList<QRectF> boxes_;
  bool areBoxesNew_ = true;
  QColor fill_;
  QColor edge_;
  double sheen_ = -1;
  double progress_ = 0;
};

}  // namespace peek
