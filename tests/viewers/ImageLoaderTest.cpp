#include "viewers/image/ImageLoader.hpp"

#include <QBuffer>
#include <QColorSpace>
#include <QImageWriter>
#include <QMimeDatabase>
#include <QPainter>
#include <QTemporaryDir>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <vector>

#include "core/FileUri.hpp"
#include "viewers/image/ImageSource.hpp"

using namespace peek;
using Catch::Approx;
using Qt::StringLiterals::operator""_s;

namespace {

// Red on the left, blue on the right, and a white corner at the top left.
QImage sample(QSize size) {
  QImage image(size, QImage::Format_RGB32);
  image.fill(Qt::blue);
  QPainter painter(&image);
  painter.fillRect(0, 0, size.width() / 2, size.height(), Qt::red);
  painter.fillRect(0, 0, size.width() / 4, size.height() / 4, Qt::white);
  return image;
}

bool isLike(QColor color, QColor wanted) {
  constexpr int kMost = 40;
  return std::abs(color.red() - wanted.red()) < kMost && std::abs(color.green() - wanted.green()) < kMost &&
         std::abs(color.blue() - wanted.blue()) < kMost;
}

struct Fixture {
  FileInfo write(const QString& name, const QByteArray& data) const {
    const QString path = folder.filePath(name);
    QFile file(path);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(data);
    file.close();
    return probeFile(uriFromPath(QFile::encodeName(path)));
  }

  FileInfo save(const QString& name, const QImage& image,
                QImageIOHandler::Transformations transformation = QImageIOHandler::TransformationNone) const {
    const QString path = folder.filePath(name);
    QImageWriter writer(path);
    writer.setQuality(95);
    writer.setTransformation(transformation);
    REQUIRE(writer.write(image));
    return probeFile(uriFromPath(QFile::encodeName(path)));
  }

  Result<ImageStep> load(const FileInfo& info, qint64 mostPixels = 0) {
    steps.clear();
    return loadImage(
        {.info = info, .mostPixels = mostPixels}, stop.get_token(),
        [this](ImageStep step) { steps.push_back(std::move(step)); }, [] { return true; });
  }

  QTemporaryDir folder;
  std::stop_source stop;
  std::vector<ImageStep> steps;
};

}  // namespace

TEST_CASE("A JPEG grows from its first rows to the whole image") {
  Fixture f;
  const auto step = f.load(f.save(u"photo.jpg"_s, sample({3'000, 2'000})));
  REQUIRE(step);
  CHECK(step->isFinal);
  CHECK(step->size == QSizeF(3'000, 2'000));
  CHECK_FALSE(step->source->hasAlpha());

  REQUIRE(f.steps.size() > 3);
  CHECK(f.steps.front().size == step->size);
  CHECK_FALSE(f.steps.front().source);
  const QImage first = f.steps[1].source->overview(0);
  CHECK(isLike(first.pixelColor(2, 2), Qt::white));
  CHECK(first.pixelColor(2, first.height() - 1).alpha() == 0);

  const QImage overview = step->source->overview(0);
  CHECK(overview.width() == 1'500);
  CHECK(isLike(overview.pixelColor(2, 1'000 - 2), Qt::red));
  CHECK(isLike(overview.pixelColor(1'490, 500), Qt::blue));
}

TEST_CASE("Images are shown the way the camera was held") {
  Fixture f;
  for (const QString& name : {u"photo.jpg"_s, u"photo.webp"_s}) {
    CAPTURE(name.toStdString());
    const FileInfo info = f.save(name, sample({400, 200}), QImageIOHandler::TransformationRotate90);
    const auto step = f.load(info);
    REQUIRE(step);
    // Not every format can store it.
    if (step->size == QSizeF(400, 200)) continue;
    CHECK(step->size == QSizeF(200, 400));
    const QImage image = step->source->overview(0);
    CHECK(isLike(image.pixelColor(190, 10), Qt::white));
    CHECK(isLike(image.pixelColor(10, 10), Qt::red));
    CHECK(isLike(image.pixelColor(100, 390), Qt::blue));
  }
}

TEST_CASE("A JPEG that is cut off shows what is there") {
  Fixture f;
  const FileInfo whole = f.save(u"whole.jpg"_s, sample({600, 400}));
  QFile file(QFile::decodeName(whole.path));
  REQUIRE(file.open(QIODevice::ReadOnly));
  const QByteArray data = file.readAll();
  const auto step = f.load(f.write(u"half.jpg"_s, data.first(data.size() * 2 / 3)));
  REQUIRE(step);
  CHECK(isLike(step->source->overview(0).pixelColor(2, 2), Qt::white));
}

TEST_CASE("Something that is no image is an error") {
  Fixture f;
  CHECK_FALSE(f.load(f.write(u"broken.png"_s, "\x89PNG\r\n\x1a\nnothing")));
  CHECK_FALSE(f.load(f.write(u"broken.jpg"_s, "\xff\xd8\xff\xe0 nothing")));
  CHECK_FALSE(f.load(f.write(u"broken.svg"_s, "<svg")));
}

TEST_CASE("An alpha channel only counts if it is used") {
  Fixture f;
  QImage image(50, 50, QImage::Format_ARGB32);
  image.fill(Qt::green);
  const auto opaque = f.load(f.save(u"opaque.png"_s, image));
  REQUIRE(opaque);
  CHECK_FALSE(opaque->source->hasAlpha());
  image.setPixelColor(7, 7, QColor(0, 0, 0, 100));
  const auto transparent = f.load(f.save(u"transparent.png"_s, image));
  REQUIRE(transparent);
  CHECK(transparent->source->hasAlpha());
}

TEST_CASE("Colors are converted to those of the screen") {
  Fixture f;
  QImage image(40, 40, QImage::Format_RGB32);
  image.fill(QColor(0, 200, 0));
  image.setColorSpace(QColorSpace::DisplayP3);
  for (const QString& name : {u"wide.jpg"_s, u"wide.png"_s}) {
    CAPTURE(name.toStdString());
    const auto step = f.load(f.save(name, image));
    REQUIRE(step);
    // This green is out of reach for sRGB, so it becomes the brightest one with the least red.
    const QColor color = step->source->overview(0).pixelColor(20, 20);
    CHECK(color.green() > 202);
    CHECK(color.red() < 5);
  }
}

TEST_CASE("Large images are left for later when nobody waits for them") {
  Fixture f;
  const auto step = f.load(f.save(u"large.png"_s, sample({300, 200})), 1'000);
  REQUIRE(step);
  CHECK(step->isPostponed);
  CHECK_FALSE(step->source);
  CHECK(step->size == QSizeF(300, 200));
}

TEST_CASE("Animations are told apart") {
  Fixture f;
  const auto step = f.load(probeFile(uriFromPath(PEEK_TEST_DATA "/three-frames.gif")));
  REQUIRE(step);
  CHECK(step->isAnimated);
  CHECK(step->size == QSizeF(16, 8));
}

TEST_CASE("A drawing is drawn in the resolution that is asked for") {
  Fixture f;
  const auto step = f.load(f.write(
      u"drawing.svg"_s,
      R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 10 10"><path fill="#f00" d="M0 0h5v10h-5z"/></svg>)"));
  REQUIRE(step);
  CHECK(step->isScalable);
  CHECK(step->size == QSizeF(10, 10));
  // At 6400 %, the edge in the middle is as sharp as at 100 %.
  const QImage tile = step->source->render(0, 64, QRect(300, 0, 40, 40), {});
  CHECK(tile.pixelColor(320 - 300 - 1, 20) == QColor(Qt::red));
  CHECK(tile.pixelColor(320 - 300, 20).alpha() == 0);
  const QImage deep = step->source->render(0, 5'000, QRect(24'990, 100, 20, 20), {});
  CHECK(deep.pixelColor(9, 10) == QColor(Qt::red));
  CHECK(deep.pixelColor(10, 10).alpha() == 0);
}

TEST_CASE("Tiles of an image fit together") {
  const ImageSource source(PixelPyramid(sample({1'001, 703})));
  const QImage original = sample({1'001, 703});
  CHECK(source.render(0, 1, QRect(100, 200, 300, 200), {}) == original.copy(100, 200, 300, 200));

  const double scale = 0.4;
  const QImage whole = source.render(0, scale, QRect(0, 0, 401, 282), {});
  const QImage piece = source.render(0, scale, QRect(180, 40, 60, 60), {});
  int farthest = 0;
  for (int y = 0; y < piece.height(); ++y) {
    for (int x = 0; x < piece.width(); ++x) {
      farthest = std::max(farthest, std::abs(qRed(piece.pixel(x, y)) - qRed(whole.pixel(x + 180, y + 40))));
    }
  }
  CHECK(farthest <= 2);
}

TEST_CASE("The halves of an image have its average color, whatever its size") {
  for (const QSize size : {QSize(1'025, 777), QSize(3, 4'001), QSize(1, 1)}) {
    CAPTURE(size.width(), size.height());
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(QColor(80, 40, 20, 100));
    const QRgb pixel = image.pixel(0, 0);
    const PixelPyramid pyramid(image);
    for (int i = 0; i < pyramid.levelCount(); ++i) {
      const QImage& level = pyramid.level(i);
      CHECK(level.pixel(0, 0) == pixel);
      CHECK(level.pixel(level.width() - 1, level.height() - 1) == pixel);
    }
    const QImage& overview = pyramid.level(pyramid.overviewLevel());
    CHECK(std::max(overview.width(), overview.height()) <= PixelPyramid::kOverviewSize);
  }
}
