#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QImage>
#include <QQuickItem>

namespace peek {

// A picture that is in memory, filling the item.
class PictureItem : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QImage image MEMBER image_ WRITE setImage RESET clear NOTIFY imageChanged)
  // Shows only its colors, flowing into each other.
  Q_PROPERTY(bool blurred MEMBER isBlurred_ NOTIFY imageChanged)

 public:
  explicit PictureItem(QQuickItem* parent = nullptr);

  void setImage(const QImage& image);

  void clear() { setImage(QImage()); }

 Q_SIGNALS:
  void imageChanged();

 protected:
  QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;

 private:
  QImage image_;
  bool isBlurred_ = false;
  bool isOutdated_ = true;
};

}  // namespace peek
