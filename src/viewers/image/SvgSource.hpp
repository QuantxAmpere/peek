#pragma once

#include <librsvg/rsvg.h>
#include <QByteArray>
#include <memory>
#include <mutex>
#include <vector>

#include "blocks/TileSource.hpp"
#include "core/Error.hpp"

namespace peek {

// A drawing, sharp at every zoom.
class SvgSource : public TileSource {
 public:
  // `path` is where pictures are looked for that the drawing refers to.
  static Result<std::shared_ptr<const SvgSource>> open(const QByteArray& data, const QByteArray& path);

  QSizeF partSize(int /*part*/) const override { return size_; }

  double sharpScale(double zoom) const override { return zoom; }

  bool hasAlpha() const override { return true; }

  QImage overview(int /*part*/) const override { return overview_; }

  double overviewScale(int /*part*/) const override { return overviewScale_; }

  QImage render(int part, double scale, QRect pixels, const std::stop_token& stop) const override;

 private:
  struct Unref {
    void operator()(void* object) const { g_object_unref(object); }
  };

  using Handle = std::unique_ptr<RsvgHandle, Unref>;

  SvgSource(QByteArray data, QByteArray path) : data_(std::move(data)), path_(std::move(path)) {}

  Result<Handle> parse() const;

  QByteArray data_;
  QByteArray path_;
  QSizeF size_;
  QImage overview_;
  double overviewScale_ = 1;
  // One thread at a time may use a handle, so there are as many as were needed at once.
  mutable std::mutex mutex_;
  mutable std::vector<Handle> handles_;
};

}  // namespace peek
