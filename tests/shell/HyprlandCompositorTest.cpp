#include "shell/HyprlandCompositor.hpp"

#include <QLocalServer>
#include <QLocalSocket>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>

#include "Wait.hpp"

using namespace peek;
using Qt::StringLiterals::operator""_s;
using Target = Compositor::Target;

namespace {

// Answers like Hyprland does.
struct FakeHyprland {
  FakeHyprland() {
    REQUIRE(requestServer.listen(folder.filePath(u".socket.sock"_s)));
    REQUIRE(eventServer.listen(folder.filePath(u".socket2.sock"_s)));
    QObject::connect(&requestServer, &QLocalServer::newConnection, [this] {
      QLocalSocket* socket = requestServer.nextPendingConnection();
      QObject::connect(socket, &QLocalSocket::readyRead, [this, socket] {
        const QByteArray request = socket->readAll();
        requests.append(request);
        socket->write(answer(request));
        socket->disconnectFromServer();
      });
    });
    QObject::connect(&eventServer, &QLocalServer::newConnection,
                     [this] { events = eventServer.nextPendingConnection(); });
  }

  QByteArray answer(const QByteArray& request) const {
    if (request == "j/monitors") {
      return R"([{"name":"DP-1","width":2560,"height":1600,"scale":1.6,"transform":0,"focused":true},
                 {"name":"DP-2","width":1920,"height":1080,"scale":1,"transform":1,"focused":false}])";
    }
    if (request == "j/activewindow") return R"({"address":"0xaaa"})";
    return request.startsWith("dispatch hl.") && !lua ? "invalid dispatcher" : "ok";
  }

  void tell(const QByteArray& event) const {
    events->write(event + '\n');
    events->flush();
    test::pass(std::chrono::milliseconds(20));
  }

  QList<QByteArray> focused() const {
    QList<QByteArray> result;
    for (const QByteArray& request : requests) {
      if (request.startsWith("dispatch")) result.append(request);
    }
    return result;
  }

  QTemporaryDir folder;
  QLocalServer requestServer;
  QLocalServer eventServer;
  QLocalSocket* events = nullptr;
  QList<QByteArray> requests;
  bool lua = true;
};

struct Fixture {
  Fixture() {
    REQUIRE(test::waitFor([&] { return hyprland.events != nullptr && compositor.currentMonitorSize(); }));
    REQUIRE(test::waitFor([&] { return hyprland.requests.contains("j/activewindow"); }));
    test::pass(std::chrono::milliseconds(20));
  }

  FakeHyprland hyprland;
  HyprlandCompositor compositor{hyprland.folder.path()};
};

QByteArray focusLua(const QByteArray& address) {
  return "dispatch hl.dsp.focus({ window = \"address:0x" + address + "\" })";
}

}  // namespace

TEST_CASE("The size of the monitor follows the focus") {
  const Fixture fixture;
  CHECK(fixture.compositor.currentMonitorSize() == QSize(1600, 1000));
  fixture.hyprland.tell("focusedmonv2>>DP-2,3");
  CHECK(fixture.compositor.currentMonitorSize() == QSize(1080, 1920));
}

TEST_CASE("The focus goes back to where Space was pressed") {
  Fixture fixture;
  SECTION("the window that was active from the start") {
    fixture.compositor.rememberOrigin();
    fixture.hyprland.tell("activewindowv2>>ccc");
    fixture.compositor.focusOrigin();
    REQUIRE(test::waitFor([&] { return !fixture.hyprland.focused().isEmpty(); }));
    CHECK(fixture.hyprland.focused() == QList{focusLua("aaa")});
  }
  SECTION("a configuration that is not in Lua") {
    fixture.hyprland.lua = false;
    fixture.hyprland.tell("activewindowv2>>bbb");
    fixture.compositor.rememberOrigin();
    fixture.compositor.focusOrigin();
    REQUIRE(test::waitFor([&] { return fixture.hyprland.focused().size() == 2; }));
    CHECK(fixture.hyprland.focused().last() == "dispatch focuswindow address:0xbbb");
  }
}

TEST_CASE("After opening a file the focus goes where the setting says") {
  Fixture fixture;
  fixture.compositor.rememberOrigin();
  SECTION("to a program that was running already") {
    fixture.compositor.focusNextWindow(Target::kProgram);
    fixture.hyprland.tell("urgent>>eee");
    CHECK(fixture.hyprland.focused() == QList{focusLua("eee")});
  }
  SECTION("to a new window, which needs no help") {
    fixture.compositor.focusNextWindow(Target::kProgram);
    fixture.hyprland.tell("openwindow>>eee,1,editor,title, with comma");
    fixture.hyprland.tell("urgent>>fff");
    CHECK(fixture.hyprland.focused().isEmpty());
  }
  SECTION("back to Thunar, again after the new window") {
    fixture.compositor.focusNextWindow(Target::kOrigin);
    fixture.hyprland.tell("openwindow>>ddd,1,peek,peek");
    fixture.hyprland.tell("openwindow>>eee,1,editor,title");
    fixture.hyprland.tell("openwindow>>fff,1,other,title");
    CHECK(fixture.hyprland.focused() == QList{focusLua("aaa"), focusLua("aaa")});
  }
}
