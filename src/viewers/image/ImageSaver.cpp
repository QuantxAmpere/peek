#include "viewers/image/ImageSaver.hpp"

#include <QBuffer>
#include <QColorSpace>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QPainter>
#include <QSaveFile>
#include <QTransform>
#include <algorithm>
#include <array>
#include <exiv2/exiv2.hpp>
#include <string_view>
#include <utility>

#include "core/FileUri.hpp"
#include "viewers/image/CancellableFile.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr int kJpegQuality = 95;
constexpr int kModernQuality = 90;  // WebP and AVIF look as good with less

std::unexpected<Error> failed(Error::Kind kind, const QString& detail) {
  return std::unexpected(Error{.kind = kind, .detail = detail});
}

// The image as it is seen, in sRGB, with as many bits as it has.
Result<QImage> readWhole(const QByteArray& path, const std::stop_token& stop) {
  CancellableFile file(QFile::decodeName(path), stop);
  if (!file.open(QIODevice::ReadOnly)) return failed(Error::Kind::kNoPermission, file.errorString());
  QImageReader reader(&file);
  reader.setDecideFormatFromContent(true);
  reader.setAutoTransform(true);
  QImage image = reader.read();
  if (stop.stop_requested()) return failed(Error::Kind::kCancelled, {});
  if (image.isNull()) return failed(Error::Kind::kBroken, reader.errorString());
  const bool isDeep = image.pixelFormat().redSize() > 8;
  const auto wanted = image.hasAlphaChannel() ? (isDeep ? QImage::Format_RGBA64 : QImage::Format_ARGB32) : (isDeep ? QImage::Format_RGBX64 : QImage::Format_RGB32);
  const QColorSpace screen(QColorSpace::SRgb);
  if (image.colorSpace().isValid() && image.colorSpace() != screen) image.convertToColorSpace(screen, wanted);
  if (image.format() != wanted) image.convertTo(wanted);
  image.setColorSpace(screen);
  return image;
}

bool isJpeg(const QByteArray& format) {
  return format == "jpg" || format == "jpeg";
}

Result<QByteArray> encoded(QImage image, const QByteArray& format) {
  if (isJpeg(format) && image.hasAlphaChannel()) {
    // Where nothing was, there is paper now, and not black.
    QImage paper(image.size(), QImage::Format_RGB32);
    paper.fill(Qt::white);
    QPainter(&paper).drawImage(0, 0, image);
    paper.setColorSpace(image.colorSpace());
    image = paper;
  }
  QByteArray bytes;
  QBuffer buffer(&bytes);
  buffer.open(QIODevice::WriteOnly);
  QImageWriter writer(&buffer, format);
  if (isJpeg(format)) writer.setQuality(kJpegQuality);
  if (format == "webp" || format == "avif") writer.setQuality(kModernQuality);
  if (!writer.write(image)) return failed(Error::Kind::kUnsupported, writer.errorString());
  return bytes;
}

// Says how the pixels of the original lie in its file, which has nothing to do with the new one.
bool isAboutPixels(const Exiv2::Exifdatum& entry) {
  static constexpr std::array<std::string_view, 24> kNames = {"ImageWidth",     "ImageLength",  "BitsPerSample",    "Compression",      "PhotometricInterpretation",
                                                              "StripOffsets",   "RowsPerStrip", "StripByteCounts",  "SamplesPerPixel",  "PlanarConfiguration",
                                                              "TileWidth",      "TileLength",   "TileOffsets",      "TileByteCounts",   "Predictor",
                                                              "ExtraSamples",   "SampleFormat", "ColorMap",         "SubIFDs",          "JPEGTables",
                                                              "NewSubfileType", "FillOrder",    "TransferFunction", "InterColorProfile"};
  const std::string group = entry.groupName();
  return group.starts_with("SubImage") || group.starts_with("Image2") || group.starts_with("Image3") || (group == "Image" && std::ranges::contains(kNames, std::string_view(entry.tagName())));
}

// Takes over what the camera and other programs have written about the image. False if there is something,
// but no place for it.
bool copyFacts(const QByteArray& from, QSize size, QByteArray& into) {
  bool hasFacts = false;
  try {
    const auto original = Exiv2::ImageFactory::open(from.toStdString());
    original->readMetadata();
    Exiv2::ExifData exif = original->exifData();
    hasFacts = !exif.empty() || !original->xmpData().empty() || !original->iptcData().empty();
    if (!hasFacts) return true;

    // The small picture inside is the old one.
    Exiv2::ExifThumb(exif).erase();
    for (auto entry = exif.begin(); entry != exif.end();)
      entry = isAboutPixels(*entry) ? exif.erase(entry) : std::next(entry);
    if (exif.findKey(Exiv2::ExifKey("Exif.Image.Orientation")) != exif.end()) exif["Exif.Image.Orientation"] = std::uint16_t{1};
    if (exif.findKey(Exiv2::ExifKey("Exif.Photo.PixelXDimension")) != exif.end()) {
      exif["Exif.Photo.PixelXDimension"] = static_cast<std::uint32_t>(size.width());
      exif["Exif.Photo.PixelYDimension"] = static_cast<std::uint32_t>(size.height());
    }
    if (exif.findKey(Exiv2::ExifKey("Exif.Photo.ColorSpace")) != exif.end()) exif["Exif.Photo.ColorSpace"] = std::uint16_t{1};  // sRGB
    Exiv2::XmpData xmp = original->xmpData();
    if (const auto turned = xmp.findKey(Exiv2::XmpKey("Xmp.tiff.Orientation")); turned != xmp.end()) turned->setValue("1");

    const auto image = Exiv2::ImageFactory::open(reinterpret_cast<const Exiv2::byte*>(into.constData()), static_cast<std::size_t>(into.size()));
    image->readMetadata();
    image->setExifData(exif);
    image->setXmpData(xmp);
    image->setIptcData(original->iptcData());
    image->writeMetadata();
    Exiv2::BasicIo& result = image->io();
    result.open();
    QByteArray bytes(static_cast<qsizetype>(result.size()), Qt::Uninitialized);
    const std::size_t count = result.read(reinterpret_cast<Exiv2::byte*>(bytes.data()), result.size());
    if (std::cmp_not_equal(count, bytes.size())) return false;
    into = bytes;
    return true;
  } catch (const std::exception&) {
    return !hasFacts;  // many formats cannot have any
  }
}

QByteArray suffixOf(const QByteArray& path) {
  return QFileInfo(QFile::decodeName(path)).suffix().toLower().toLatin1();
}

}  // namespace

bool canWriteImage(const QByteArray& format) {
  static const QList<QByteArray> kFormats = QImageWriter::supportedImageFormats();
  return kFormats.contains(format.toLower());
}

QString editedName(const QString& name, bool hasAlpha) {
  const QFileInfo file(name);
  const QString suffix = file.suffix();
  const QString other = hasAlpha ? u"png"_s : u"jpg"_s;
  return file.completeBaseName() + u"-edited."_s + (canWriteImage(suffix.toLatin1()) ? suffix : other);
}

Result<SaveResult> saveImage(const SaveRequest& request, const std::stop_token& stop) {
  const FileInfo target = probeFile(uriFromPath(request.to));
  if (request.known && target.key() != *request.known) return SaveResult::kHasChanged;
  if (request.isNew && target.exists) return failed(Error::Kind::kNoPermission, u"There is a file with this name already."_s);
  // A new name says what it should be. The old one may be wrong, and what is inside counts.
  const bool isSame = request.to == request.from;
  const QByteArray format = isSame ? QImageReader::imageFormat(QFile::decodeName(request.from)) : suffixOf(request.to);
  if (!canWriteImage(format)) {
    if (isSame) return SaveResult::kIsReadOnly;
    return failed(Error::Kind::kUnsupported, format.isEmpty() ? u"The name needs an ending like .jpg or .png."_s : u"There is no way to write .%1 files."_s.arg(QString::fromLatin1(format)));
  }
  auto read = readWhole(request.from, stop);
  if (!read) return std::unexpected(read.error());
  QImage image = *std::move(read);
  request.edit.colors.apply(image);
  if (request.edit.quarters != 0) image = image.transformed(QTransform().rotate(90 * request.edit.quarters));
  if (image.isNull()) return failed(Error::Kind::kTooLarge, u"There is not enough memory."_s);
  const QSize size = image.size();
  auto bytes = encoded(std::move(image), format);
  if (!bytes) return std::unexpected(bytes.error());
  const bool hasAll = copyFacts(request.from, size, *bytes);
  if (stop.stop_requested()) return failed(Error::Kind::kCancelled, {});

  // Next to the old one until it is complete. Keeps the permissions, and follows links.
  QSaveFile file(QFile::decodeName(request.to));
  if (!file.open(QIODevice::WriteOnly) || file.write(*bytes) != bytes->size() || !file.commit()) return failed(Error::Kind::kNoPermission, file.errorString());
  return hasAll ? SaveResult::kSaved : SaveResult::kSavedWithoutFacts;
}

}  // namespace peek
