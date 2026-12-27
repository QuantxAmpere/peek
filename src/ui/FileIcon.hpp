#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QImage>
#include <QQuickItem>

namespace peek {

// Shows the desktop's icon for a kind of file.
class FileIcon : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QString mimeType READ mimeType WRITE setMimeType NOTIFY mimeTypeChanged)

 public:
  explicit FileIcon(QQuickItem* parent = nullptr);

  QString mimeType() const { return mimeType_; }

  void setMimeType(const QString& type);

 Q_SIGNALS:
  void mimeTypeChanged();

 protected:
  QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;
  void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
  void itemChange(ItemChange change, const ItemChangeData& data) override;

 private:
  void refresh();

  QString mimeType_;
  QImage image_;
  bool imageChanged_ = false;
};

}  // namespace peek
