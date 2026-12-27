#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <memory>

#include "blocks/TileSource.hpp"
#include "core/JobPool.hpp"

namespace peek {

// What a document hands to its TileSurface. The source gets replaced whenever a better one is there.
class TileProvider : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")

 public:
  explicit TileProvider(JobPool& jobs, QObject* parent = nullptr) : QObject(parent), jobs_(jobs) {}

  JobPool& jobs() const { return jobs_; }

  const std::shared_ptr<const TileSource>& source() const { return source_; }

  void setSource(std::shared_ptr<const TileSource> source) {
    source_ = std::move(source);
    Q_EMIT sourceChanged();
  }

  // The same content, but its parts have other places or sizes, or more overviews. What is drawn already
  // stays.
  void setLayout(std::shared_ptr<const TileSource> source) {
    source_ = std::move(source);
    Q_EMIT layoutChanged();
  }

 Q_SIGNALS:
  void sourceChanged();
  void layoutChanged();

 private:
  JobPool& jobs_;
  std::shared_ptr<const TileSource> source_;
};

}  // namespace peek
