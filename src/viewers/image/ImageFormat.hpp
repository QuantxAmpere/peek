#pragma once

#include <QImage>
#include <QImageIOHandler>

namespace peek {

// Into sRGB, and into one of the two formats that everything else works with: RGB32 if nothing shines
// through, else ARGB32_Premultiplied.
QImage preparedImage(QImage image);

// Turns and mirrors an image the way that the camera was held.
QImage uprightImage(QImage image, QImageIOHandler::Transformations transformation);

}  // namespace peek
