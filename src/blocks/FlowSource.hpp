#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QImage>
#include <QObject>
#include <memory>

#include "blocks/FlowLayout.hpp"

namespace peek {

// Something that a FlowItem can show. Lives on the GUI thread.
class FlowSource : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")

 public:
  using QObject::QObject;

  // Null until there is one.
  virtual std::shared_ptr<const FlowLayout> layout() const = 0;

  // Null if it is not there yet; asking makes it load, and pictureLoaded() tells when it is.
  virtual QImage picture(const QString& path) = 0;

 Q_SIGNALS:
  void layoutChanged();
  void pictureLoaded(const QString& path);
};

}  // namespace peek
