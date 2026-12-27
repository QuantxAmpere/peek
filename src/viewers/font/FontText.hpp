#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QImage>
#include <QPointer>
#include <QQuickItem>

#include "viewers/font/FontDocument.hpp"

namespace peek {

// A line of text in the font of a document, cut off where the item ends. `implicitHeight` has room for one
// line.
class FontText : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(peek::FontDocument* font MEMBER font_ WRITE setFont NOTIFY changed)
  Q_PROPERTY(QString text MEMBER text_ NOTIFY changed)
  Q_PROPERTY(int glyph MEMBER glyph_ NOTIFY changed)  // this one instead of the text, if it is not -1
  Q_PROPERTY(double size MEMBER size_ NOTIFY changed)
  Q_PROPERTY(QColor color MEMBER color_ NOTIFY changed)

 public:
  explicit FontText(QQuickItem* parent = nullptr);

  void setFont(FontDocument* font);

 Q_SIGNALS:
  void changed();

 protected:
  void updatePolish() override;
  QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;
  void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
  void itemChange(ItemChange change, const ItemChangeData& data) override;

 private:
  QPointer<FontDocument> font_;
  QString text_;
  int glyph_ = -1;
  double size_ = 16;
  QColor color_;
  QImage image_;
  bool isOutdated_ = true;
  Job drawing_;
};

}  // namespace peek
