#include "viewers/image/ImageLoader.hpp"

#include <QColorSpace>
#include <QColorTransform>
#include <QImageReader>
#include <algorithm>
#include <optional>

#include "viewers/image/CancellableFile.hpp"
#include "viewers/image/ImageFormat.hpp"
#include "viewers/image/ImageSource.hpp"
#include "viewers/image/JpegReader.hpp"
#include "viewers/image/PictureSource.hpp"
#include "viewers/image/SvgSource.hpp"
#include "viewers/image/Thumbnail.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr qint64 kMostBytes = qint64{2} * 1024 * 1024 * 1024;
constexpr qint64 kThumbnailFrom =
    qint64{4} * 1000 * 1000;  // smaller images are decoded faster than looking for one
constexpr int kRowsAtOnce = 16;
constexpr int kBytesPerPixel = 4;

std::unexpected<Error> failed(Error::Kind kind, const QString& detail) {
  return std::unexpected(Error{.kind = kind, .detail = detail});
}

qint64 pixelsOf(QSize size) {
  return qint64{size.width()} * size.height();
}

ImageStep finished(PixelPyramid pyramid) {
  const QSize size = pyramid.size();
  const qint64 bytes = pyramid.bytes();
  return {.size = size,
          .source = std::make_shared<const ImageSource>(std::move(pyramid)),
          .isFinal = true,
          .bytes = bytes};
}

std::optional<QColorTransform> transformOf(const QByteArray& profile) {
  if (profile.isEmpty()) return std::nullopt;
  const QColorSpace space = QColorSpace::fromIccProfile(profile);
  const QColorSpace wanted(QColorSpace::SRgb);
  if (!space.isValid() || space == wanted || space.colorModel() != QColorSpace::ColorModel::Rgb)
    return std::nullopt;
  return space.transformationToColorSpace(wanted);
}

// The rows of the image so far, over a thumbnail if there is one.
class GrowingPicture {
 public:
  GrowingPicture(const PixelPyramid& pyramid, const QImage& thumbnail)
      : pyramid_(pyramid), level_(pyramid.overviewLevel()) {
    const QSize size = pyramid.level(level_).size();
    if (thumbnail.isNull()) {
      picture_ = QImage(size, QImage::Format_ARGB32_Premultiplied);
      picture_.fill(Qt::transparent);
    } else {
      picture_ = thumbnail.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                     .convertToFormat(QImage::Format_RGB32);
    }
  }

  const QImage& update() {
    const QImage& level = pyramid_.level(level_);
    const int finished = pyramid_.finishedRows(level_);
    for (; rows_ < finished; ++rows_)
      std::copy_n(level.constScanLine(rows_), level.bytesPerLine(), picture_.scanLine(rows_));
    return picture_;
  }

 private:
  const PixelPyramid& pyramid_;
  int level_;
  QImage picture_;
  int rows_ = 0;
};

struct Progress {
  const std::stop_token& stop;
  const std::function<void(ImageStep)>& publish;
  const std::function<bool()>& isDue;
};

// Nothing if QImageReader should do it.
std::optional<ImageStep> loadJpeg(const FileInfo& info, QImageIOHandler::Transformations transformation,
                                  const QImage& storedThumbnail, const Progress& progress) {
  CancellableFile file(QFile::decodeName(info.path), progress.stop);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Unbuffered)) return std::nullopt;
  JpegReader reader(file);
  if (!reader.readHeader()) return std::nullopt;
  const auto toScreen = transformOf(reader.colorProfile());
  PixelPyramid pyramid(reader.size(), false);
  if (pyramid.isNull() || !reader.start()) return std::nullopt;

  const QSize size = reader.size();
  const bool isTurned = transformation.testFlag(QImageIOHandler::TransformationRotate90);
  const QSize upright = isTurned ? size.transposed() : size;
  // The thumbnail is upright, the rows are not yet.
  GrowingPicture picture(pyramid,
                         transformation == QImageIOHandler::TransformationNone ? storedThumbnail : QImage());
  int row = 0;
  while (row < size.height()) {
    if (progress.stop.stop_requested()) return ImageStep{};
    const int first = row;
    const int last = std::min(size.height(), row + kRowsAtOnce);
    bool isGood = true;
    for (; row < last && isGood; ++row)
      isGood = reader.readRow(pyramid.row(row));
    if (!isGood) return std::nullopt;
    if (toScreen) {
      QImage rows(pyramid.row(first), size.width(), last - first, qsizetype{size.width()} * kBytesPerPixel,
                  QImage::Format_RGB32);
      rows.applyColorTransform(*toScreen);
    }
    pyramid.setFinishedRows(row);
    if (row < size.height() && progress.isDue()) {
      const QImage soFar = uprightImage(picture.update().copy(), transformation);
      progress.publish(
          {.size = upright, .source = std::make_shared<const PictureSource>(soFar, upright, true)});
    }
  }
  if (transformation == QImageIOHandler::TransformationNone) return finished(std::move(pyramid));
  return finished(PixelPyramid(uprightImage(pyramid.level(0), transformation)));
}

Result<ImageStep> loadSvg(const FileInfo& info) {
  QFile file(QFile::decodeName(info.path));
  if (!file.open(QIODevice::ReadOnly)) return failed(Error::Kind::kNoPermission, file.errorString());
  auto source = SvgSource::open(file.readAll(), info.path);
  if (!source) return std::unexpected(source.error());
  const QSizeF size = (*source)->partSize(0);
  const qint64 bytes = (*source)->overview(0).sizeInBytes();
  return ImageStep{
      .size = size, .source = *std::move(source), .isScalable = true, .isFinal = true, .bytes = bytes};
}

Error::Kind kindOf(QImageReader::ImageReaderError error) {
  switch (error) {
    case QImageReader::FileNotFoundError:
      return Error::Kind::kNotFound;
    case QImageReader::UnsupportedFormatError:
      return Error::Kind::kUnsupported;
    default:
      return Error::Kind::kBroken;
  }
}

}  // namespace

bool isSvg(const FileInfo& info) {
  return info.mime.name().startsWith("image/svg+xml"_L1);
}

Result<ImageStep> loadImage(const ImageRequest& request, const std::stop_token& stop,
                            const std::function<void(ImageStep)>& publish,
                            const std::function<bool()>& isDue) {
  const FileInfo& info = request.info;
  if (isSvg(info)) return loadSvg(info);

  CancellableFile file(QFile::decodeName(info.path), stop);
  if (!file.open(QIODevice::ReadOnly)) return failed(Error::Kind::kNoPermission, file.errorString());
  QImageReader reader(&file);
  reader.setDecideFormatFromContent(true);
  reader.setAutoTransform(true);
  const QImageIOHandler::Transformations transformation = reader.transformation();
  QSize size = reader.size();
  if (transformation.testFlag(QImageIOHandler::TransformationRotate90)) size.transpose();
  if (pixelsOf(size) * kBytesPerPixel > kMostBytes) {
    return failed(Error::Kind::kTooLarge, u"%1 × %2 pixels"_s.arg(size.width()).arg(size.height()));
  }
  QImage thumbnail;
  if (size.isValid()) {
    publish({.size = size});
    if (pixelsOf(size) >= kThumbnailFrom) {
      thumbnail = desktopThumbnail(info);
      if (thumbnail.isNull()) thumbnail = embeddedThumbnail(info, transformation);
    }
    if (!thumbnail.isNull()) {
      thumbnail = preparedImage(std::move(thumbnail));
      publish({.size = size, .source = std::make_shared<const PictureSource>(thumbnail, size)});
    }
    if (request.mostPixels > 0 && pixelsOf(size) > request.mostPixels) {
      return ImageStep{.size = size, .isPostponed = true};
    }
  }

  if (reader.format() == "jpeg") {
    auto step = loadJpeg(info, transformation, thumbnail, {.stop = stop, .publish = publish, .isDue = isDue});
    if (step) return *std::move(step);
  }
  const bool isAnimated = reader.supportsAnimation() && reader.imageCount() != 1;
  QImage image = reader.read();
  if (stop.stop_requested()) return ImageStep{};
  if (image.isNull()) return failed(kindOf(reader.error()), reader.errorString());
  image = preparedImage(std::move(image));
  if (isAnimated) {
    const qint64 bytes = image.sizeInBytes();
    const QSize frame = image.size();
    return ImageStep{.size = frame,
                     .source = std::make_shared<const PictureSource>(std::move(image), frame),
                     .isAnimated = true,
                     .isFinal = true,
                     .bytes = bytes};
  }
  PixelPyramid pyramid(std::move(image));
  if (pyramid.isNull()) return failed(Error::Kind::kTooLarge, u"There is not enough memory."_s);
  return finished(std::move(pyramid));
}

}  // namespace peek
