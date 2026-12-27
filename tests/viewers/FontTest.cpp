#include <QFile>
#include <QGuiApplication>
#include <QProcess>
#include <algorithm>
#include <catch2/catch_test_macros.hpp>

#include "viewers/font/FontFace.hpp"
#include "viewers/font/FontFacts.hpp"

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

// Any font of the system, because every one of them is larger than all other files in tests/data together.
QByteArray anyFont() {
  QProcess find;
  find.start(u"fc-match"_s, {u"--format=%{file}"_s, u"sans:lang=en:scalable=true:fontformat=TrueType"_s});
  if (!find.waitForFinished()) return {};
  QFile file(QString::fromLocal8Bit(find.readAllStandardOutput()));
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool isEmpty(const QImage& image) {
  const std::span bytes(image.constBits(), static_cast<std::size_t>(image.sizeInBytes()));
  return std::ranges::all_of(bytes, [](uchar each) { return each == 0; });
}

}  // namespace

TEST_CASE("What a font says about itself, and drawing with it") {
  const QByteArray data = anyFont();
  if (data.isEmpty()) SKIP("There is no font.");
  const auto font = FontFace::open(data, 0);
  REQUIRE(font);
  const FontFacts facts = FontFacts::read(**font);
  CHECK_FALSE(facts.family.isEmpty());
  CHECK(facts.letters == u"Ag"_s);
  CHECK(facts.sample.startsWith(u"The quick"_s));
  REQUIRE_FALSE(facts.blocks.empty());
  CHECK(facts.blocks.front().name == u"Basic Latin"_s);
  qint64 glyphs = 0;
  for (const GlyphBlock& block : facts.blocks)
    glyphs += static_cast<qint64>(block.glyphs.size());
  CHECK(glyphs >= facts.characters);
  CHECK_FALSE(FontFacts::faceNames(data).isEmpty());

  const FontWish wish{.text = u"Ag"_s, .pixels = 40, .width = 100, .color = Qt::black};
  const QImage image = (*font)->draw(wish);
  CHECK(image.size() == QSize(100, FontFace::heightFor(40)));
  CHECK_FALSE(isEmpty(image));
  const QRectF outline = (*font)->outline(wish).boundingRect();
  CHECK(outline.width() > 20);
  CHECK(outline.bottom() > 40 * 1.08);  // the g reaches below the line
  CHECK_FALSE(isEmpty(
      (*font)->drawCells(std::vector<std::uint32_t>{facts.blocks.front().glyphs.back().glyph}, 56, wish)));
  // What does not fit is cut off, and nothing is written beside the picture.
  CHECK((*font)->draw({.text = u"WWWWWWWWWW"_s, .pixels = 200, .width = 30, .color = Qt::black}).width() ==
        30);
}

TEST_CASE("Damaged fonts") {
  CHECK(FontFace::open("this is not a font", 0).error().kind == Error::Kind::kBroken);
  QByteArray data = anyFont();
  if (data.isEmpty()) SKIP("There is no font.");
  data.truncate(data.size() / 2);
  if (const auto font = FontFace::open(data, 0)) (void)FontFacts::read(**font);
}

TEST_CASE("Names of characters") {
  CHECK(characterName(U'a') == u"LATIN SMALL LETTER A"_s);
  CHECK(characterName(U'€') == u"EURO SIGN"_s);
}
