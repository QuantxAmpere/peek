#include "session/DocumentStore.hpp"

#include <catch2/catch_test_macros.hpp>

#include "session/FakeDocument.hpp"

using namespace peek;
using test::FakeDocument;
using test::fakeFile;

namespace {

struct Fixture {
  Fixture() {
    FakeDocument::instant = true;
    FakeDocument::cost = 0;
  }

  void show(const QByteArray& uri) { store.show(store.open(fakeFile(uri)).document.get()); }

  JobPool jobs;
  Positions positions{jobs, QStringLiteral("/nowhere")};
  ViewerRegistry registry{{test::fakeType("any", [](const FileInfo&) { return 1; })}};
  DocumentStore store{registry, Context{.jobs = jobs, .positions = positions}};
};

}  // namespace

TEST_CASE("A preloaded document is the one that gets shown") {
  Fixture fixture;
  fixture.store.preload(fakeFile("a"));
  const FakeDocument* preloaded = FakeDocument::all().value("a");
  REQUIRE(preloaded != nullptr);
  CHECK_FALSE(preloaded->isActive);
  CHECK(fixture.store.open(fakeFile("a")).document.get() == preloaded);
  CHECK(preloaded->isActive);
}

TEST_CASE("An unfinished preload is dropped when the selection moves on") {
  Fixture fixture;
  FakeDocument::instant = false;
  fixture.store.preload(fakeFile("a"));
  fixture.store.preload(fakeFile("b"));
  CHECK(FakeDocument::all().keys() == QList<QByteArray>{"b"});
  fixture.store.cancelPreload();
  CHECK(FakeDocument::all().isEmpty());
}

TEST_CASE("A changed file is loaded again") {
  Fixture fixture;
  fixture.show("a");
  FileInfo changed = fakeFile("a");
  changed.stat.stx_mtime.tv_sec = 5;
  const auto* before = FakeDocument::all().value("a");
  CHECK(fixture.store.open(changed).document.get() != before);
}

TEST_CASE("Only the last few files are remembered") {
  Fixture fixture;
  for (const char* uri : {"a", "b", "c", "d", "e", "f"})
    fixture.show(uri);
  CHECK(FakeDocument::all().keys() == QList<QByteArray>{"c", "d", "e", "f"});
  fixture.show("c");
  fixture.show("g");
  CHECK(FakeDocument::all().keys() == QList<QByteArray>{"c", "e", "f", "g"});
}

TEST_CASE("Large files are not remembered, but the shown one stays") {
  Fixture fixture;
  FakeDocument::cost = qint64{400} << 20;
  fixture.show("a");
  fixture.show("b");
  CHECK(FakeDocument::all().keys() == QList<QByteArray>{"b"});
  fixture.store.clear();
  CHECK(FakeDocument::all().size() == 1);
  fixture.store.show(nullptr);
  fixture.store.clear();
  CHECK(FakeDocument::all().isEmpty());
}
