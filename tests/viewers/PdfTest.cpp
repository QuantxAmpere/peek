#include <QTemporaryDir>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <thread>

#include "Wait.hpp"
#include "core/FileUri.hpp"
#include "viewers/pdf/PageNavigator.hpp"
#include "viewers/pdf/PdfDocument.hpp"

using namespace peek;
using Catch::Approx;
using Qt::StringLiterals::operator""_s;

namespace {

const QByteArray kPages = PEEK_TEST_DATA "/pages.pdf";

bool isInk(QRgb pixel) {
  return qGray(pixel) < 200;
}

bool hasInk(const QImage& image) {
  for (int y = 0; y < image.height(); ++y) {
    for (int x = 0; x < image.width(); ++x)
      if (isInk(image.pixel(x, y))) return true;
  }
  return false;
}

// A document in a view of 1000 x 800 pixels.
struct Fixture {
  explicit Fixture(QJsonObject place = {})
      : positions(jobs, folder.filePath(u"positions.json"_s)),
        document(remembering(std::move(place)), Context{.jobs = jobs, .positions = positions}) {
    pages.setProperty("animated", false);
    pages.setDocument(&document);
    pages.setView({1000, 800});
    document.load(JobPriority::kInteractive);
    REQUIRE(test::waitFor([this] { return document.isReady(); }));
  }

  FileInfo remembering(QJsonObject place) {
    if (!place.isEmpty()) positions.remember(kPages, std::move(place));
    return probeFile(uriFromPath(kPages));
  }

  QTemporaryDir folder;
  JobPool jobs;
  Positions positions;
  PdfDocument document;
  PageNavigator pages;
};

}  // namespace

// tests/data/pages.pdf: three pages. 1: 200 x 300 points with a title at the top, a filled box from (20, 150)
// to (120, 200), a link to page 3 on it and one to example.org above. 2: 300 x 200, turned by 90 degrees. 3:
// 200 x 300.

TEST_CASE("The pages of a PDF have their sizes, turned as they should be") {
  const auto file = MuPdf::open(kPages);
  REQUIRE(file);
  REQUIRE((*file)->pageCount() == 3);
  CHECK((*file)->pageSize(0) == QSizeF(200, 300));
  CHECK((*file)->pageSize(1) == QSizeF(200, 300));
  CHECK((*file)->pageSize(2) == QSizeF(200, 300));
}

TEST_CASE("Tiles of a page fit together, on every thread") {
  const auto file = MuPdf::open(kPages);
  REQUIRE(file);
  const QImage whole = (*file)->render(0, 2.5, {0, 0, 500, 750}, {});
  REQUIRE(hasInk(whole));
  CHECK(whole.pixel(0, 0) == 0xffffffff);
  std::array<QImage, 6> tiles;
  {
    std::vector<std::jthread> threads;
    threads.reserve(tiles.size());
    for (int i = 0; i < 6; ++i) {
      threads.emplace_back([&, i] {
        tiles[static_cast<std::size_t>(i)] =
            (*file)->render(0, 2.5, {(i % 2) * 250, (i / 2) * 250, 250, 250}, {});
      });
    }
  }
  for (int i = 0; i < 6; ++i)
    CHECK(tiles[static_cast<std::size_t>(i)] == whole.copy((i % 2) * 250, (i / 2) * 250, 250, 250));
}

TEST_CASE("Links lead to pages or out of the document") {
  const Fixture f;
  REQUIRE(f.document.layout().count() == 3);
  const QPointF page = f.document.layout().position(0);
  const PdfLinkTarget inside = f.document.linkAt(page + QPointF(50, 125));
  CHECK(inside.page == 2);
  const PdfLinkTarget outside = f.document.linkAt(page + QPointF(50, 75));
  CHECK(outside.page == -1);
  CHECK(outside.url == QUrl(u"https://example.org/"_s));
  CHECK_FALSE(f.document.linkAt(page + QPointF(190, 290)).isValid());
}

TEST_CASE("Paragraphs are found for the outline") {
  const auto file = MuPdf::open(kPages);
  REQUIRE(file);
  const auto blocks = (*file)->blocks(0);
  REQUIRE_FALSE(blocks.empty());
  CHECK(QRectF(0, 0, 200, 60).contains(blocks.front()));
}

TEST_CASE("Files that are no PDF or have a password are errors") {
  const QTemporaryDir folder;
  QFile broken(folder.filePath(u"broken.pdf"_s));
  REQUIRE(broken.open(QIODevice::WriteOnly));
  broken.write("%PDF-1.7\nnothing");
  broken.close();
  CHECK_FALSE(MuPdf::open(QFile::encodeName(broken.fileName())));
  const auto locked = MuPdf::open(PEEK_TEST_DATA "/locked.pdf");
  REQUIRE_FALSE(locked);
  CHECK(locked.error().kind == Error::Kind::kEncrypted);
}

TEST_CASE("Pages lie below each other") {
  const PageLayout layout({{200, 300}, {400, 100}, {200, 300}});
  CHECK(layout.width() == 400);
  CHECK(layout.height() == 700 + (4 * PageLayout::kGap));
  CHECK(layout.position(1) == QPointF(-200, 300 + (2 * PageLayout::kGap)));
  CHECK(layout.pageAt(0) == 0);
  CHECK(layout.pageAt(layout.top(1) - 1) == 0);
  CHECK(layout.pageAt(layout.top(1)) == 1);
  CHECK(layout.pageAt(1e9) == 2);
}

TEST_CASE("A document opens at the width of the window, at its start") {
  Fixture f;
  CHECK(f.pages.zoom() == Approx(5));
  CHECK(f.pages.vertical()->position() == 0);
  CHECK(f.pages.fitsWidth());
}

TEST_CASE("The place under the pointer stays there while zooming") {
  Fixture f;
  f.pages.goTo(1, 0);
  while (f.pages.vertical()->isMoving())
    f.pages.vertical()->advance(0.006);
  const QPointF pointer(700, 300);
  const QPointF before = f.pages.contentAt(pointer);
  f.pages.zoomBy(1.4, pointer);
  CHECK(f.pages.zoom() == Approx(7));
  CHECK(f.pages.contentAt(pointer).x() == Approx(before.x()));
  CHECK(f.pages.contentAt(pointer).y() == Approx(before.y()));
}

TEST_CASE("A double click shows the whole page and goes back") {
  Fixture f;
  f.pages.goTo(1, 0);
  while (f.pages.vertical()->isMoving())
    f.pages.vertical()->advance(0.006);
  f.pages.toggleWhole({500, 100});
  CHECK(f.pages.zoom() == Approx(800.0 / 316));
  CHECK(f.pages.center().y() == Approx(f.document.layout().top(1) + 150));
  f.pages.toggleWhole({500, 400});
  CHECK(f.pages.zoom() == Approx(5));
  CHECK(f.pages.center().y() == Approx(f.document.layout().top(1) + 150));
}

TEST_CASE("The place is remembered, also in a window of another size") {
  Fixture f({{u"page"_s, 1}, {u"offset"_s, 0.5}, {u"zoom"_s, 0}});
  CHECK(f.pages.place().page == 1);
  CHECK(f.pages.place().offset == Approx(0.5));
  f.pages.setView({600, 700});
  CHECK(f.pages.zoom() == Approx(3));
  CHECK(f.pages.place().page == 1);
  CHECK(f.pages.place().offset == Approx(0.5));

  f.pages.vertical()->jumpTo(f.document.layout().top(2) * f.pages.zoom());
  f.document.deactivate();
  CHECK(f.positions.find(kPages).value(u"page"_s) == 2);
}

TEST_CASE("A place that the new version of a file does not have any more is the last page") {
  const Fixture f({{u"page"_s, 40}, {u"offset"_s, 0.0}, {u"zoom"_s, 1.0}});
  CHECK(f.pages.place().page >= 1);
  CHECK(f.pages.percent() == Approx(100));
}
