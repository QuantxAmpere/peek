#pragma once

#include <QByteArray>
#include <list>

#include "viewers/image/ColorAdjustments.hpp"

namespace peek {

// What was done to an image and is not in its file yet.
struct ImageEdit {
  int quarters = 0;  // turned clockwise, 0 to 3
  ColorAdjustments colors;

  bool operator==(const ImageEdit&) const = default;

  bool isNothing() const { return *this == ImageEdit(); }
};

// Remembers it for the images that were edited last, also after their documents are gone.
class ImageEdits {
 public:
  static constexpr std::size_t kMost = 20;

  // All images share it. Only for the GUI thread.
  static ImageEdits& all();

  ImageEdit of(const QByteArray& uri) const;
  void keep(const QByteArray& uri, const ImageEdit& edit);

 private:
  struct Entry {
    QByteArray uri;
    ImageEdit edit;
  };

  std::list<Entry> entries_;  // the last one changed is the first
};

}  // namespace peek
