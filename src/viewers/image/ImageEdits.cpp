#include "viewers/image/ImageEdits.hpp"

#include <algorithm>

namespace peek {

ImageEdits& ImageEdits::all() {
  static ImageEdits instance;
  return instance;
}

ImageEdit ImageEdits::of(const QByteArray& uri) const {
  const auto known = std::ranges::find(entries_, uri, &Entry::uri);
  return known == entries_.end() ? ImageEdit() : known->edit;
}

void ImageEdits::keep(const QByteArray& uri, const ImageEdit& edit) {
  std::erase_if(entries_, [&uri](const Entry& entry) { return entry.uri == uri; });
  if (!edit.isNothing()) entries_.push_front({.uri = uri, .edit = edit});
  if (entries_.size() > kMost) entries_.pop_back();
}

}  // namespace peek
