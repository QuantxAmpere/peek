#include "shell/ThunarHider.hpp"

#include <catch2/catch_test_macros.hpp>

#include "Wait.hpp"

using namespace peek;
using std::chrono_literals::operator""ms;

namespace {

constexpr ipc::ViewId kView{.client = 1, .view = 1};
constexpr ipc::ViewId kOther{.client = 1, .view = 2};

struct Fixture {
  QByteArrayList done;
  ThunarHider hider{{.close = [this](ipc::ViewId view) { note("close", view); },
                     .hide = [this](ipc::ViewId view) { note("hide", view); },
                     .show = [this](ipc::ViewId view) { note("show", view); }},
                    40ms};

  void note(const char* what, ipc::ViewId view) { done.append(what + (' ' + QByteArray::number(view.view))); }
};

}  // namespace

TEST_CASE("Thunar hides behind a program and comes back") {
  Fixture fixture;
  fixture.hider.windowOpened("a", "editor");
  CHECK(fixture.done.isEmpty());
  fixture.hider.fileOpened(kView, true);
  CHECK(fixture.done.isEmpty());
  fixture.hider.windowOpened("b", "Thunar");
  CHECK(fixture.done.isEmpty());
  fixture.hider.windowOpened("c", "editor");
  CHECK(fixture.done == QByteArrayList{"hide 1"});
  fixture.hider.windowClosed("a");
  CHECK(fixture.done.size() == 1);
  fixture.hider.windowClosed("c");
  CHECK(fixture.done == QByteArrayList{"hide 1", "show 1"});
}

TEST_CASE("Without coming back, Thunar closes") {
  Fixture fixture;
  fixture.hider.fileOpened(kView, false);
  fixture.hider.windowOpened("a", "editor");
  fixture.hider.windowClosed("a");
  CHECK(fixture.done == QByteArrayList{"close 1"});
}

TEST_CASE("A window that comes too late is not the one of the program") {
  Fixture fixture;
  fixture.hider.fileOpened(kView, true);
  test::pass(60ms);
  fixture.hider.windowOpened("a", "editor");
  CHECK(fixture.done.isEmpty());
}

TEST_CASE("The first window can be a picture that is shown while the program starts") {
  Fixture fixture;
  fixture.hider.fileOpened(kView, true);
  fixture.hider.windowOpened("splash", "office");
  fixture.hider.windowOpened("main", "office");
  fixture.hider.windowClosed("splash");
  CHECK(fixture.done == QByteArrayList{"hide 1"});
  fixture.hider.windowClosed("main");
  CHECK(fixture.done == QByteArrayList{"hide 1", "show 1"});
}

TEST_CASE("Windows that are opened later have nothing to do with it") {
  Fixture fixture;
  fixture.hider.fileOpened(kView, true);
  fixture.hider.windowOpened("a", "editor");
  test::pass(60ms);
  fixture.hider.windowOpened("b", "browser");
  fixture.hider.windowClosed("a");
  CHECK(fixture.done == QByteArrayList{"hide 1", "show 1"});
}

TEST_CASE("Every window of Thunar comes back for its own program") {
  Fixture fixture;
  fixture.hider.fileOpened(kView, true);
  fixture.hider.windowOpened("a", "editor");
  fixture.hider.fileOpened(kOther, true);
  fixture.hider.windowOpened("b", "editor");
  fixture.hider.windowClosed("a");
  CHECK(fixture.done == QByteArrayList{"hide 1", "hide 2", "show 1"});
  SECTION("if it still exists") {
    fixture.hider.clientGone(1);
    fixture.hider.windowClosed("b");
    CHECK(fixture.done.size() == 3);
  }
  SECTION("and when that is closed") {
    fixture.hider.windowClosed("b");
    CHECK(fixture.done.last() == "show 2");
  }
}
