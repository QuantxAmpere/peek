#include "viewers/image/ImageFormat.hpp"

#include <QColorSpace>
#include <QTransform>
#include <cstdint>
#include <span>

namespace peek {
namespace {

// Many images have an alpha channel that they do not use.
bool isOpaque(const QImage& image) {
  if (!image.hasAlphaChannel()) return true;
  for (int y = 0; y < image.height(); ++y) {
    const std::span row(reinterpret_cast<const std::uint32_t*>(image.constScanLine(y)),
                        static_cast<std::size_t>(image.width()));
    std::uint32_t all = 0xffffffff;
    for (const std::uint32_t pixel : row)
      all &= pixel;
    if (all < 0xff000000) return false;
  }
  return true;
}

}  // namespace

QImage preparedImage(QImage image) {
  const auto format = image.hasAlphaChannel() ? QImage::Format_ARGB32_Premultiplied : QImage::Format_RGB32;
  const QColorSpace space = image.colorSpace();
  const QColorSpace wanted(QColorSpace::SRgb);
  if (space.isValid() && space != wanted) {
    image.convertToColorSpace(wanted, format);
  }
  if (image.format() != format) image.convertTo(format);
  if (format != QImage::Format_RGB32 && isOpaque(image)) image.reinterpretAsFormat(QImage::Format_RGB32);
  return image;
}

QImage uprightImage(QImage image, QImageIOHandler::Transformations transformation) {
  if (transformation == QImageIOHandler::TransformationRotate270)
    return image.transformed(QTransform().rotate(270));
  Qt::Orientations flip;
  if (transformation.testFlag(QImageIOHandler::TransformationMirror)) flip |= Qt::Horizontal;
  if (transformation.testFlag(QImageIOHandler::TransformationFlip)) flip |= Qt::Vertical;
  if (flip) image = std::move(image).flipped(flip);
  if (transformation.testFlag(QImageIOHandler::TransformationRotate90))
    return image.transformed(QTransform().rotate(90));
  return image;
}

}  // namespace peek
