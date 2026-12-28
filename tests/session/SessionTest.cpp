#include "TestContext.hpp"
#include "session/Session.hpp"

#include <catch2/catch_test_macros.hpp>

#include "Wait.hpp"
#include "session/FakeDocument.hpp"

using namespace peek;
using test::FakeDocument;
using std::chrono_literals::operator""ms;
using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

namespace {

constexpr ipc::ViewId kView{.client = 1, .view = 1};
constexpr ipc::ViewId kOtherView{.client = 1, .view = 2};

class FakeSurface : public PreviewSurface {
 public:
  void present(const Content& content) override {
    last = content;
    shown.append(content.document == nullptr ? QByteArray() : content.document->info().uri);
  }

  void open() override { isOpen = true; }

  void close() override { isOpen = false; }

  Content last;
  QList<QByteArray> shown;
  bool isOpen = false;
};

struct Fixture {
  Fixture() {
    FakeDocument::instant = true;
    FakeDocument::cost = 0;
  }

  bool shows(const QByteArray& uri) const { return surface.isOpen && surface.last.document != nullptr && surface.last.document->info().uri == uri; }

  void open(const QByteArray& uri) {
    session.preview(kView, {uri});
    REQUIRE(test::waitFor([&] { return shows(uri); }));
  }

  TestContext surroundings;
  JobPool& jobs = surroundings.jobs;
  std::chrono::milliseconds diskTakes{0};
  int probes = 0;
  QList<ipc::Move> moves;
  FakeSurface surface;
  ViewerRegistry registry{{
      test::fakeType(
          "slow", [](const FileInfo& info) { return info.uri.startsWith("slow") ? 5 : 0; }, Preload::kAfterPause),
      test::fakeType(
          "markdown", [](const FileInfo& info) { return info.uri.endsWith(".md") ? 5 : 0; }, Preload::kAlways, Side::kText),
      test::fakeType(
          "code", [](const FileInfo& info) { return info.uri.endsWith(".txt") ? 5 : 0; }, Preload::kAlways, Side::kText),
      test::fakeType("image", [](const FileInfo& info) { return info.uri.endsWith(".png") ? 5 : 0; }),
      test::fakeType(
          "binary", [](const FileInfo&) { return 0; }, Preload::kNever, Side::kBinary),
      test::fakeType(
          "any", [](const FileInfo&) { return 1; }, Preload::kAlways, Side::kBinary),
  }};
  DocumentStore store{registry, surroundings.context()};
  Session session{store,
                  Session::Ports{.surface = surface,
                                 .probe =
                                     [this](JobPriority priority, const QByteArray& uri, Session::ProbeDone done) {
                                       ++probes;
                                       return jobs.run(
                                           priority, &session,
                                           [uri, takes = diskTakes](const std::stop_token&) {
                                             std::this_thread::sleep_for(takes);
                                             return test::fakeFile(uri);
                                           },
                                           std::move(done));
                                     },
                                 .sendMove = [this](ipc::ViewId, ipc::Move move) { moves.append(move); }},
                  Session::Timing{.forgetAfter = 60ms}};
};

}  // namespace

TEST_CASE("Space opens and closes") {
  Fixture fixture;
  fixture.open("a");
  CHECK(fixture.session.isVisible());
  CHECK(fixture.session.state().value("uri"_L1).toString() == "a"_L1);
  fixture.session.preview(kView, {"a"});
  CHECK_FALSE(fixture.session.isVisible());
  CHECK_FALSE(fixture.surface.isOpen);
}

TEST_CASE("Space on another file shows that one") {
  Fixture fixture;
  fixture.open("a");
  fixture.open("b");
  CHECK(fixture.session.isVisible());
}

TEST_CASE("Closing while the window is not there yet") {
  Fixture fixture;
  fixture.session.preview(kView, {"a"});
  fixture.session.close();
  test::pass(40ms);
  CHECK_FALSE(fixture.surface.isOpen);
}

TEST_CASE("A slow disk does not keep the window from opening") {
  Fixture fixture;
  fixture.diskTakes = 100ms;
  fixture.session.preview(kView, {"a"});
  REQUIRE(test::waitFor([&] { return fixture.surface.isOpen; }));
  CHECK(fixture.surface.last.document == nullptr);
  CHECK(fixture.surface.last.name == "a"_L1);
  CHECK(test::waitFor([&] { return fixture.shows("a"); }));
}

TEST_CASE("The preview follows the view it was opened from") {
  Fixture fixture;
  fixture.open("a");
  fixture.session.selectionChanged(kOtherView, {"x"});
  fixture.session.selectionChanged(kView, {});
  fixture.session.selectionChanged(kView, {"b", "c"});
  test::pass(50ms);
  CHECK(fixture.shows("a"));
  fixture.session.selectionChanged(kView, {"b"});
  CHECK(test::waitFor([&] { return fixture.shows("b"); }));
}

TEST_CASE("Files that are only passed by are not loaded") {
  Fixture fixture;
  fixture.open("a");
  const int before = fixture.probes;
  for (const char* uri : {"b", "c", "d", "e", "f"})
    fixture.session.selectionChanged(kView, {uri});
  REQUIRE(test::waitFor([&] { return fixture.shows("f"); }));
  CHECK(fixture.probes - before == 2);  // the first after a pause, and the last
  CHECK_FALSE(fixture.surface.shown.contains("c"));
}

TEST_CASE("Going back to the file that is still shown") {
  Fixture fixture;
  fixture.open("a");
  fixture.session.selectionChanged(kView, {"b"});
  fixture.session.selectionChanged(kView, {"a"});
  test::pass(120ms);
  CHECK(fixture.shows("a"));
}

TEST_CASE("The old file stays for a moment while the next one loads") {
  Fixture fixture;
  fixture.open("a");
  FakeDocument::instant = false;
  fixture.session.selectionChanged(kView, {"b"});
  REQUIRE(test::waitFor([] { return FakeDocument::all().contains("b"); }));
  CHECK(fixture.shows("a"));
  SECTION("until the next one is ready") {
    FakeDocument::all().value("b")->finish();
    CHECK(fixture.shows("b"));
  }
  SECTION("but not for long") {
    CHECK(test::waitFor([&] { return fixture.shows("b"); }));
    CHECK(fixture.surface.last.document->stage() == Document::Stage::kLoading);
  }
}

TEST_CASE("A file that was saved is shown again without a gap") {
  Fixture fixture;
  fixture.open("a");
  QString said;
  QObject::connect(&fixture.session, &Session::saved, [&said](const QString& text) { said = text; });
  FakeDocument::instant = false;
  Q_EMIT FakeDocument::all().value("a")->saved("b", u"Saved"_s);
  CHECK(said == u"Saved"_s);
  REQUIRE(test::waitFor([] { return FakeDocument::all().contains("b"); }));
  // Longer than another file would have to be waited for.
  test::pass(80ms);
  CHECK(fixture.shows("a"));
  FakeDocument::all().value("b")->finish();
  CHECK(fixture.shows("b"));
}

TEST_CASE("Holding a move key does not pile up") {
  Fixture fixture;
  fixture.open("a");
  for (int i = 0; i < 5; ++i)
    fixture.session.move(0, 1, i > 0);
  CHECK(fixture.moves == QList<ipc::Move>{{.dy = 1, .wrap = true}});
  fixture.session.selectionChanged(kView, {"b"});
  REQUIRE(fixture.moves.size() == 2);
  CHECK_FALSE(fixture.moves.last().wrap);  // a held key stops at the last file
  CHECK(test::waitFor([&] {                // no answer, as at the last file
    fixture.session.move(0, -1, true);
    return fixture.moves.size() == 3;
  }));
}

TEST_CASE("Move keys go through several selected files") {
  Fixture fixture;
  fixture.session.preview(kView, {"a", "b", "c"});
  REQUIRE(test::waitFor([&] { return fixture.shows("a"); }));
  CHECK(fixture.surface.last.place.count == 3);
  fixture.session.move(-1, 0, true);
  fixture.session.move(0, 1, false);
  REQUIRE(test::waitFor([&] { return fixture.shows("b"); }));
  fixture.session.move(1, 0, false);
  REQUIRE(test::waitFor([&] { return fixture.shows("c"); }));
  CHECK(fixture.surface.last.place.index == 2);
  CHECK(fixture.moves.isEmpty());
  SECTION("and from the last to the first") {
    fixture.session.move(0, 1, true);
    CHECK(fixture.surface.last.place.index == 2);
    fixture.session.move(0, 1, false);
    REQUIRE(test::waitFor([&] { return fixture.shows("a"); }));
    fixture.session.step(-1);
    REQUIRE(test::waitFor([&] { return fixture.shows("c"); }));
  }
  SECTION("and Space still closes") {
    fixture.session.preview(kView, {"a", "b", "c"});
    CHECK_FALSE(fixture.session.isVisible());
  }
}

TEST_CASE("The preview outlives Thunar") {
  Fixture fixture;
  fixture.open("a");
  fixture.session.clientGone(kView.client);
  fixture.session.move(0, 1, false);
  CHECK(fixture.shows("a"));
  CHECK(fixture.moves.isEmpty());
}

TEST_CASE("Selecting preloads, by the rule of the type") {
  Fixture fixture;
  fixture.session.selectionChanged(kView, {"a"});
  REQUIRE(test::waitFor([] { return FakeDocument::all().contains("a"); }));
  CHECK(FakeDocument::all().value("a")->loadedAs == JobPriority::kPreload);
  CHECK_FALSE(fixture.surface.isOpen);
  fixture.session.selectionChanged(kView, {"slow"});
  test::pass(60ms);
  CHECK_FALSE(FakeDocument::all().contains("slow"));
  CHECK(test::waitFor([] { return FakeDocument::all().contains("slow"); }));
}

TEST_CASE("A file that cannot be opened is explained by the viewer for everything else") {
  Fixture fixture;
  FakeDocument::instant = false;
  fixture.open("slow");
  FakeDocument::all().value("slow")->breakDown();
  CHECK(fixture.surface.last.viewer->name == "any");
  CHECK_FALSE(fixture.surface.last.document->errorText().isEmpty());
  CHECK(fixture.session.state().value("stage"_L1).toString() == "failed"_L1);
  CHECK(fixture.session.state().value("viewer"_L1).toString() == "slow"_L1);
}

TEST_CASE("Memory is given back some time after closing") {
  Fixture fixture;
  fixture.open("a");
  const auto* document = FakeDocument::all().value("a");
  fixture.session.close();
  CHECK_FALSE(document->isActive);
  CHECK(FakeDocument::all().contains("a"));
  CHECK(test::waitFor([] { return FakeDocument::all().isEmpty(); }));
  fixture.open("a");
}

TEST_CASE("Text can be seen as bytes, and bytes as text") {
  Fixture f;
  const auto viewer = [&f] { return f.surface.last.viewer->name; };
  const auto side = [&f] { return f.surface.last.side; };

  f.open("a.md");
  CHECK((viewer() == "markdown" && side() == Side::kText));
  CHECK(f.session.showsText());
  f.session.switchSide();
  CHECK((viewer() == "binary" && side() == Side::kBinary));
  CHECK_FALSE(f.session.showsText());
  CHECK(f.shows("a.md"));
  f.session.switchSide();
  CHECK((viewer() == "markdown" && side() == Side::kText));

  f.session.switchSide();
  f.session.selectionChanged(kView, {"b.txt"});  // only this file was meant
  REQUIRE(test::waitFor([&] { return f.shows("b.txt"); }));
  CHECK((viewer() == "code" && side() == Side::kText));

  f.session.selectionChanged(kView, {"c.bin"});
  REQUIRE(test::waitFor([&] { return f.shows("c.bin"); }));
  CHECK((viewer() == "any" && side() == Side::kBinary));
  f.session.switchSide();
  CHECK((viewer() == "code" && side() == Side::kText));
  f.session.switchSide();
  CHECK(viewer() == "any");

  f.session.selectionChanged(kView, {"d.png"});
  REQUIRE(test::waitFor([&] { return f.shows("d.png"); }));
  CHECK(side() == Side::kNone);
  f.session.switchSide();
  CHECK(viewer() == "image");
}

TEST_CASE("A broken file can still be seen as text") {
  Fixture f;
  FakeDocument::instant = false;
  f.session.preview(kView, {"a.md"});
  REQUIRE(test::waitFor([&] { return FakeDocument::all().contains("a.md"); }));
  FakeDocument::instant = true;  // for what explains it
  FakeDocument::all()["a.md"]->breakDown();
  REQUIRE(test::waitFor([&] { return f.surface.last.viewer != nullptr && f.surface.last.viewer->name == "any"; }));
  CHECK(f.surface.last.side == Side::kBinary);
  CHECK_FALSE(f.session.showsText());
  f.session.switchSide();
  CHECK(f.surface.last.viewer->name == "code");
  CHECK(f.session.showsText());
}

TEST_CASE("The place in the folder is shown, and the buttons go through it in order") {
  Fixture fixture;
  fixture.session.preview(kView, {"a"}, {.index = 3, .count = 13});
  REQUIRE(test::waitFor([&] { return fixture.shows("a"); }));
  CHECK(fixture.surface.last.canMove);
  CHECK(fixture.surface.last.place == ipc::Place{.index = 3, .count = 13});
  fixture.session.step(1);
  CHECK(fixture.moves == QList<ipc::Move>{{.dx = 1, .dy = 1, .wrap = true}});
  fixture.session.selectionChanged(kView, {"b"}, {.index = 4, .count = 13});
  REQUIRE(test::waitFor([&] { return fixture.shows("b"); }));
  CHECK(fixture.surface.last.place.index == 4);
}

TEST_CASE("The buttons go through several selected files") {
  Fixture fixture;
  fixture.session.preview(kView, {"a", "b", "c"});
  REQUIRE(test::waitFor([&] { return fixture.shows("a"); }));
  CHECK(fixture.surface.last.place == ipc::Place{.index = 0, .count = 3});
  fixture.session.step(1);
  REQUIRE(test::waitFor([&] { return fixture.shows("b"); }));
  CHECK(fixture.surface.last.place.index == 1);
  CHECK(fixture.moves.isEmpty());
}

TEST_CASE("A file from the command line has no others around it") {
  Fixture fixture;
  fixture.session.preview(std::nullopt, {"a"});
  REQUIRE(test::waitFor([&] { return fixture.shows("a"); }));
  CHECK_FALSE(fixture.surface.last.canMove);
  CHECK(fixture.surface.last.place.count == 0);
}
