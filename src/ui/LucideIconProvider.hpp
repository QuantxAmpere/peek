#pragma once

#include <QQuickImageProvider>

namespace peek {

// The icons of the interface: image://lucide/settings/ffebdbb2, where the end is the color.
class LucideIconProvider : public QQuickImageProvider {
 public:
  LucideIconProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

  QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;
};

}  // namespace peek
