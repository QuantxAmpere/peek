#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QPointer>
#include <QPolygonF>
#include <QQuickItem>
#include <vector>

#include "viewers/font/FontDocument.hpp"

namespace peek {

// The outline of a text in the font of a document, that draws itself. It is where FontText draws the same.
class LetterOutline : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(peek::FontDocument* font MEMBER font_ NOTIFY changed)
  Q_PROPERTY(QString text MEMBER text_ NOTIFY changed)
  Q_PROPERTY(double size MEMBER size_ NOTIFY changed)
  Q_PROPERTY(QColor color MEMBER color_ NOTIFY changed)
  Q_PROPERTY(double progress MEMBER progress_ WRITE setProgress NOTIFY progressChanged)  // 0 to 1

 public:
  explicit LetterOutline(QQuickItem* parent = nullptr);

  void setProgress(double progress);

 Q_SIGNALS:
  void changed();
  void progressChanged();

 protected:
  void updatePolish() override;
  QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;

 private:
  QPointer<FontDocument> font_;
  QString text_;
  double size_ = 16;
  QColor color_;
  double progress_ = 1;
  QList<QPolygonF> lines_;
  Job drawing_;
};

}  // namespace peek
