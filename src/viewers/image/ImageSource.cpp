#include "viewers/image/ImageSource.hpp"

#include <QPainter>
#include <algorithm>
#include <cmath>

namespace peek {

QSizeF ImageSource::partSize(int /*part*/) const {
  return pyramid_.size();
}

double ImageSource::sharpScale(double zoom) const {
  return std::min(1.0, zoom);  // more pixels than it has would show nothing new
}

QImage ImageSource::overview(int /*part*/) const {
  return pyramid_.level(pyramid_.overviewLevel());
}

double ImageSource::overviewScale(int /*part*/) const {
  return std::ldexp(1.0, -pyramid_.overviewLevel());
}

QImage ImageSource::render(int /*part*/, double scale, QRect pixels, const std::stop_token& /*stop*/) const {
  // From the smallest level that still has enough pixels, so that at most four of them become one.
  int index = 0;
  while (index + 1 < pyramid_.levelCount() && std::ldexp(1.0, -(index + 1)) >= scale)
    ++index;
  const QImage& level = pyramid_.level(index);
  const double left = scale * std::ldexp(1.0, index);
  if (left == 1) return level.copy(pixels);
  QImage tile(pixels.size(), level.format());
  // Beyond the edge there is nothing: the last pixel may be only partly covered.
  tile.fill(level.hasAlphaChannel() ? Qt::transparent : Qt::black);
  QPainter painter(&tile);
  painter.setCompositionMode(QPainter::CompositionMode_Source);
  painter.setRenderHint(QPainter::SmoothPixmapTransform);
  const QRectF from(pixels.x() / left, pixels.y() / left, pixels.width() / left, pixels.height() / left);
  painter.drawImage(QRectF(QPointF(), pixels.size()), level, from);
  return tile;
}

}  // namespace peek
