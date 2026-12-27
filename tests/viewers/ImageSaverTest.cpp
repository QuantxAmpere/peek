#include "viewers/image/ImageSaver.hpp"

#include <QColorSpace>
#include <QFile>
#include <QImageReader>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>
#include <exiv2/exiv2.hpp>

#include "core/FileUri.hpp"

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

// Red on the left, blue on the right.
QImage twoColors(QImage::Format format = QImage::Format_RGB32) {
  QImage image(80, 40, format);
  image.fill(Qt::red);
  for (int y = 0; y < image.height(); ++y) {
    for (int x = image.width() / 2; x < image.width(); ++x)
      image.setPixelColor(x, y, Qt::blue);
  }
  return image;
}

struct Folder {
  QTemporaryDir folder;

  QByteArray path(const QString& name) const { return QFile::encodeName(folder.filePath(name)); }

  QByteArray add(const QString& name, const QImage& image) const {
    REQUIRE(image.save(folder.filePath(name)));
    return path(name);
  }
};

FileKey keyOf(const QByteArray& path) {
  return probeFile(uriFromPath(path)).key();
}

int distance(const QColor& one, const QColor& other) {
  return std::max({std::abs(one.red() - other.red()), std::abs(one.green() - other.green()),
                   std::abs(one.blue() - other.blue())});
}

}  // namespace

TEST_CASE("Adjusting colors") {
  const auto changed = [](const ColorAdjustments& by, const QColor& color) {
    QImage image(1, 1, QImage::Format_ARGB32);
    image.setPixelColor(0, 0, color);
    by.apply(image);
    return image.pixelColor(0, 0);
  };
  const QColor some(200, 100, 50);
  CHECK(changed({}, some) == some);
  CHECK(changed({.brightness = -100}, some) == QColor(100, 50, 25));
  CHECK(changed({.brightness = 100}, some) == QColor(255, 200, 100));
  CHECK(changed({.contrast = -100}, some) == QColor(128, 128, 128));
  CHECK(changed({.contrast = 50}, QColor(128, 64, 192)) == QColor(129, 1, 255));
  const QColor gray = changed({.isGray = true}, some);
  CHECK(gray == QColor(118, 118, 118));
  // Without color there is nothing to turn, and saturation cannot bring it back.
  CHECK(changed({.isGray = true, .saturation = 100, .hue = 90}, some) == gray);
  CHECK(changed({.saturation = -100}, some) == gray);
  CHECK(distance(changed({.hue = 180}, changed({.hue = -180}, QColor(120, 100, 110))),
                 QColor(120, 100, 110)) <= 2);
  // What shines through still does.
  CHECK(changed({.brightness = -100}, QColor(200, 100, 50, 7)) == QColor(100, 50, 25, 7));
}

TEST_CASE("Deep images are adjusted in their own depth") {
  QImage image(1, 1, QImage::Format_RGBX64);
  image.setPixelColor(0, 0, QColor::fromRgba64(40'001, 20'001, 10'001));
  ColorAdjustments{.brightness = -100}.apply(image);
  CHECK(image.format() == QImage::Format_RGBX64);
  CHECK(std::abs(image.pixelColor(0, 0).rgba64().red() - 20'000) <= 1);
}

TEST_CASE("Edits of the last twenty images are remembered") {
  ImageEdits edits;
  for (int i = 0; i < 25; ++i)
    edits.keep(QByteArray::number(i), {.quarters = 1, .colors = {}});
  CHECK(edits.of("0").isNothing());
  CHECK(edits.of("5").quarters == 1);
  edits.keep("5", {.quarters = 2, .colors = {}});
  edits.keep("new", {.quarters = 1, .colors = {}});
  CHECK(edits.of("5").quarters == 2);
  CHECK(edits.of("6").isNothing());
  edits.keep("5", {});
  CHECK(edits.of("5").isNothing());
}

TEST_CASE("Saving turns the image and changes its colors") {
  const Folder folder;
  const QByteArray path = folder.add(u"a.png"_s, twoColors());
  QFile(QFile::decodeName(path)).setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup);
  const auto permissions = QFile(QFile::decodeName(path)).permissions();
  const SaveRequest request{
      .from = path, .to = path, .edit = {.quarters = 1, .colors = {.isGray = true}}, .known = keyOf(path)};
  REQUIRE(saveImage(request, {}) == SaveResult::kSaved);
  const QImage saved(QFile::decodeName(path));
  CHECK(saved.size() == QSize(40, 80));
  CHECK(saved.pixelColor(20, 5) == QColor(54, 54, 54));
  CHECK(saved.pixelColor(20, 75) == QColor(18, 18, 18));
  CHECK(QFile(QFile::decodeName(path)).permissions() == permissions);
  CHECK(QDir(folder.folder.path()).entryList(QDir::Files).size() == 1);

  // It is not the file any more that was opened.
  CHECK(saveImage(request, {}) == SaveResult::kHasChanged);
}

TEST_CASE("Facts from the camera stay, except for those that are not true any more") {
  const Folder folder;
  const QByteArray path = folder.add(u"a.jpg"_s, twoColors());
  {
    const auto image = Exiv2::ImageFactory::open(path.toStdString());
    image->readMetadata();
    Exiv2::ExifData exif;
    exif["Exif.Image.Model"] = "A camera";
    exif["Exif.Image.Orientation"] = std::uint16_t{6};  // to be turned clockwise
    exif["Exif.Photo.PixelXDimension"] = std::uint32_t{80};
    exif["Exif.Photo.PixelYDimension"] = std::uint32_t{40};
    Exiv2::ExifThumb(exif).setJpegThumbnail(path.toStdString());
    image->setExifData(exif);
    image->writeMetadata();
  }
  REQUIRE(saveImage({.from = path, .to = path, .edit = {.quarters = 1, .colors = {}}, .known = {}}, {}) ==
          SaveResult::kSaved);

  // Turned by the camera and once more.
  QImageReader reader(QFile::decodeName(path));
  CHECK(reader.transformation() == QImageIOHandler::TransformationNone);
  const QImage saved = reader.read();
  CHECK(saved.size() == QSize(80, 40));
  CHECK(distance(saved.pixelColor(10, 20), Qt::blue) < 12);
  const auto image = Exiv2::ImageFactory::open(path.toStdString());
  image->readMetadata();
  Exiv2::ExifData& exif = image->exifData();
  CHECK(exif["Exif.Image.Model"].toString() == "A camera");
  CHECK(exif["Exif.Image.Orientation"].toInt64() == 1);
  CHECK(exif["Exif.Photo.PixelXDimension"].toInt64() == 80);
  CHECK(Exiv2::ExifThumbC(exif).copy().empty());

  CHECK(saveImage({.from = path, .to = folder.path(u"b.bmp"_s), .edit = {}, .known = {}}, {}) ==
        SaveResult::kSavedWithoutFacts);
}

TEST_CASE("Images in other formats and depths") {
  const Folder folder;
  QImage clear = twoColors(QImage::Format_ARGB32);
  clear.setPixelColor(0, 0, Qt::transparent);
  const QByteArray path = folder.add(u"a.png"_s, clear);
  REQUIRE(saveImage({.from = path, .to = folder.path(u"b.jpg"_s), .edit = {}, .known = {}}, {}));
  // Where nothing was is paper.
  CHECK(distance(QImage(folder.folder.filePath(u"b.jpg"_s)).pixelColor(0, 0), Qt::white) < 140);
  REQUIRE(saveImage({.from = path, .to = folder.path(u"b.webp"_s), .edit = {}, .known = {}}, {}));
  CHECK(QImage(folder.folder.filePath(u"b.webp"_s)).pixelColor(0, 0).alpha() == 0);

  const QByteArray deep = folder.add(u"deep.png"_s, twoColors(QImage::Format_RGBA64));
  REQUIRE(saveImage({.from = deep, .to = deep, .edit = {.quarters = 2, .colors = {}}, .known = {}}, {}));
  CHECK(QImage(QFile::decodeName(deep)).depth() == 64);

  QImage wide = twoColors();
  wide.setColorSpace(QColorSpace::DisplayP3);
  const QByteArray p3 = folder.add(u"p3.png"_s, wide);
  REQUIRE(saveImage({.from = p3, .to = p3, .edit = {.quarters = 1, .colors = {}}, .known = {}}, {}));
  CHECK(QImage(QFile::decodeName(p3)).colorSpace() == QColorSpace(QColorSpace::SRgb));
}

TEST_CASE("What cannot be saved leaves everything as it was") {
  const Folder folder;
  const QByteArray path = folder.add(u"a.png"_s, twoColors());
  const auto known = keyOf(path);
  CHECK_FALSE(saveImage({.from = path, .to = folder.path(u"b.xyz"_s), .edit = {}, .known = {}}, {}));
  CHECK_FALSE(saveImage({.from = path, .to = folder.path(u"b"_s), .edit = {}, .known = {}}, {}));
  CHECK_FALSE(saveImage({.from = path, .to = folder.path(u"no/b.png"_s), .edit = {}, .known = {}}, {}));
  CHECK_FALSE(saveImage({.from = path, .to = path, .edit = {}, .known = {}, .isNew = true}, {}));
  // Only its name says that it is an image.
  QFile broken(folder.folder.filePath(u"c.png"_s));
  REQUIRE(broken.open(QIODevice::WriteOnly));
  broken.write("nothing");
  broken.close();
  const QByteArray nothing = folder.path(u"c.png"_s);
  CHECK(saveImage({.from = nothing, .to = nothing, .edit = {}, .known = {}}, {}) == SaveResult::kIsReadOnly);
  CHECK(keyOf(path) == known);
  CHECK(QDir(folder.folder.path()).entryList(QDir::Files).size() == 2);
}

TEST_CASE("Names for edited images") {
  CHECK(editedName(u"photo.jpg"_s, false) == u"photo-edited.jpg"_s);
  CHECK(editedName(u"a.b.PNG"_s, true) == u"a.b-edited.PNG"_s);
  CHECK(editedName(u"photo.cr2"_s, false) == u"photo-edited.jpg"_s);
  CHECK(editedName(u"drawing.psd"_s, true) == u"drawing-edited.png"_s);
}
