#pragma once

#include <QSizeF>

#include "blocks/TileProvider.hpp"
#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/image/FramePlayer.hpp"
#include "viewers/image/ImageLoader.hpp"

namespace peek {

// A photo, a picture, a drawing or an animation.
class ImageDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(QSizeF size READ size NOTIFY sizeChanged)  // empty until it is known
  Q_PROPERTY(bool scalable READ isScalable NOTIFY sizeChanged)
  Q_PROPERTY(peek::TileProvider* tiles READ tiles CONSTANT)

 public:
  static const ViewerType kType;

  ImageDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;
  void deactivate() override;

  qint64 memoryCost() const override { return bytes_; }

  QSizeF size() const { return size_; }

  bool isScalable() const { return isScalable_; }  // sharp at every size

  TileProvider* tiles() { return &tiles_; }

 Q_SIGNALS:
  void sizeChanged();

 private:
  void start(JobPriority priority, qint64 mostPixels);
  void take(ImageStep step);
  void describe();

  JobPool& jobs_;
  TileProvider tiles_;
  FramePlayer player_;
  Job loading_;
  Job readingFacts_;
  QSizeF size_;
  bool isScalable_ = false;
  bool isAnimated_ = false;
  bool isActive_ = false;
  bool isPostponed_ = false;  // too large to load it before anyone wants to see it
  QString camera_;
  qint64 bytes_ = 0;
};

}  // namespace peek
