#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QColor>
#include <QQuickItem>
#include <vector>

#include "blocks/FrameClock.hpp"
#include "viewers/media/MediaDocument.hpp"

namespace peek {

// The sound over its whole length as bars. New ones grow out of the middle.
class WaveformItem : public QQuickItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(peek::MediaDocument* document READ document WRITE setDocument NOTIFY documentChanged)
  Q_PROPERTY(double duration MEMBER duration_ WRITE setDuration NOTIFY changed)
  Q_PROPERTY(double position MEMBER position_ WRITE setPosition NOTIFY changed)
  Q_PROPERTY(QColor color MEMBER color_ WRITE setColor NOTIFY changed)
  Q_PROPERTY(int growing MEMBER growing_ NOTIFY changed)

 public:
  explicit WaveformItem(QQuickItem* parent = nullptr);

  MediaDocument* document() const { return document_; }

  void setDocument(MediaDocument* document);
  void setDuration(double seconds);
  void setPosition(double seconds);
  void setColor(const QColor& color);

  Q_INVOKABLE void replay();  // all bars grow again

 Q_SIGNALS:
  void documentChanged();
  void changed();

 protected:
  QSGNode* updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override;
  void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

 private:
  struct Bar {
    Waveform::Piece piece;
    double grown = 0;  // 0 to 1
  };

  void measure();
  void grow(double seconds);

  QPointer<MediaDocument> document_;
  double duration_ = 0;
  double position_ = 0;
  QColor color_;
  int growing_ = 0;  // milliseconds
  std::vector<Bar> bars_;
  FrameClock clock_;
};

}  // namespace peek
