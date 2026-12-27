#include "ui/LucideIconProvider.hpp"

#include <QBuffer>
#include <QColor>
#include <QFile>
#include <QImageReader>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr QSize kDefaultSize(24, 24);

}  // namespace

QImage LucideIconProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize) {
  const qsizetype slash = id.indexOf(u'/');
  QFile file(u":/icons/"_s + id.first(slash) + u".svg"_s);
  if (!file.open(QIODevice::ReadOnly)) return {};
  const QColor color = QColor::fromString(u'#' + id.sliced(slash + 1));
  QByteArray svg = file.readAll();
  svg.replace("currentColor", color.name(QColor::HexRgb).toLatin1());
  QBuffer buffer(&svg);
  QImageReader reader(&buffer, "svg");
  const QSize wanted = requestedSize.isEmpty() ? kDefaultSize : requestedSize;
  reader.setScaledSize(wanted);
  if (size != nullptr) *size = wanted;
  return reader.read();
}

}  // namespace peek
