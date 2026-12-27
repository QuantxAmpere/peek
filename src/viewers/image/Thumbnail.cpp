#include "viewers/image/Thumbnail.hpp"

#include <QCryptographicHash>
#include <QStandardPaths>
#include <exiv2/exiv2.hpp>

#include "viewers/image/ImageFormat.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr std::size_t kSmallestUseful = 160;  // pixels in width

}  // namespace

QImage desktopThumbnail(const FileInfo& info) {
  const QString name =
      QString::fromLatin1(QCryptographicHash::hash(info.uri, QCryptographicHash::Md5).toHex()) + u".png"_s;
  const QString folder =
      QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/thumbnails/"_s;
  for (const QLatin1StringView size : {"xx-large"_L1, "x-large"_L1, "large"_L1, "normal"_L1}) {
    QImage image(folder + size + u'/' + name);
    if (image.isNull()) continue;
    if (image.text(u"Thumb::MTime"_s).toLongLong() == info.stat.stx_mtime.tv_sec) return image;
  }
  return {};
}

QImage embeddedThumbnail(const FileInfo& info, QImageIOHandler::Transformations transformation) {
  try {
    const auto file = Exiv2::ImageFactory::open(info.path.toStdString());
    file->readMetadata();
    const Exiv2::PreviewManager manager(*file);
    for (const Exiv2::PreviewProperties& each : manager.getPreviewProperties()) {
      if (each.width_ < kSmallestUseful) continue;
      const Exiv2::PreviewImage preview = manager.getPreviewImage(each);
      const auto bytes = QByteArray::fromRawData(reinterpret_cast<const char*>(preview.pData()),
                                                 static_cast<qsizetype>(preview.size()));
      return uprightImage(QImage::fromData(bytes), transformation);
    }
  } catch (const std::exception&) {
    return {};  // files without any metadata end here as well
  }
  return {};
}

}  // namespace peek
