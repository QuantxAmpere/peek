#pragma once

#include <QSize>
#include <functional>
#include <memory>
#include <stop_token>

#include "blocks/TileSource.hpp"
#include "core/Error.hpp"
#include "core/FileInfo.hpp"

namespace peek {

// A step on the way to the whole image.
struct ImageStep {
  QSizeF size;  // known before anything else
  std::shared_ptr<const TileSource> source = {};
  bool isScalable = false;  // sharp at every size
  bool isAnimated = false;  // the source is the first frame
  bool isFinal = false;
  bool isPostponed = false;  // too many pixels for the request, so this is all
  qint64 bytes = 0;
};

struct ImageRequest {
  FileInfo info;
  // Decode only this many pixels; of larger images, only a thumbnail. 0 for no limit.
  qint64 mostPixels = 0;
};

// Loads an image, best things first: its size, a thumbnail, its rows as they are decoded, and the whole.
// `publish` gets the steps on the way, `isDue` says whether it is time for another picture.
Result<ImageStep> loadImage(const ImageRequest& request, const std::stop_token& stop,
                            const std::function<void(ImageStep)>& publish,
                            const std::function<bool()>& isDue);

bool isSvg(const FileInfo& info);

}  // namespace peek
