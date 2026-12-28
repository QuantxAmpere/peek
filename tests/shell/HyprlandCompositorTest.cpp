#include "shell/HyprlandCompositor.hpp"

#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTemporaryDir>
#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstring>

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
    QObject::connect(&eventServer, &QLocalServer::newConnection, [this] { events = eventServer.nextPendingConnection(); });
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

TEST_CASE("Hyprland is not asked for what it does by itself, because that would move the mouse") {
  Fixture fixture;
  fixture.compositor.rememberOrigin();
  fixture.hyprland.tell("openwindow>>ddd,1,peek,peek");
  fixture.hyprland.tell("activewindowv2>>ddd");
  fixture.compositor.focusOrigin();
  CHECK(fixture.hyprland.focused().isEmpty());
  SECTION("Thunar gets the focus") {
    fixture.hyprland.tell("closewindow>>ddd");
    fixture.hyprland.tell("activewindowv2>>");
    fixture.hyprland.tell("activewindowv2>>aaa");
    test::pass(std::chrono::milliseconds(200));
    CHECK(fixture.hyprland.focused().isEmpty());
  }
  SECTION("another window gets it") {
    fixture.hyprland.tell("closewindow>>ddd");
    fixture.hyprland.tell("activewindowv2>>eee");
    REQUIRE(test::waitFor([&] { return !fixture.hyprland.focused().isEmpty(); }));
    CHECK(fixture.hyprland.focused() == QList{focusLua("aaa")});
  }
  SECTION("Space is pressed again before that is known") {
    fixture.compositor.rememberOrigin();
    fixture.hyprland.tell("closewindow>>ddd");
    fixture.hyprland.tell("activewindowv2>>aaa");
    fixture.hyprland.tell("openwindow>>fff,1,peek,peek");
    fixture.hyprland.tell("activewindowv2>>fff");
    fixture.compositor.focusOrigin();
    fixture.hyprland.tell("closewindow>>fff");
    REQUIRE(test::waitFor([&] { return !fixture.hyprland.focused().isEmpty(); }));
    CHECK(fixture.hyprland.focused() == QList{focusLua("aaa")});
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

TEST_CASE("Windows of other programs") {
  Fixture fixture;
  QByteArrayList told;
  QObject::connect(&fixture.compositor, &Compositor::windowOpened, [&told](const QByteArray& window, const QByteArray& program) { told << window + ' ' + program; });
  QObject::connect(&fixture.compositor, &Compositor::windowClosed, [&told](const QByteArray& window) { told << "-" + window; });
  fixture.hyprland.tell("openwindow>>ddd,1,peek,peek");
  fixture.hyprland.tell("openwindow>>eee,1,editor,title");
  fixture.hyprland.tell("closewindow>>eee");
  fixture.compositor.focusNextWindow(Target::kProgram);
  fixture.hyprland.tell("urgent>>fff");
  CHECK(told == QByteArrayList{"eee editor", "-eee", "fff "});
}

// While a connection is open without a request, Hyprland answers nobody, and the desktop stands still. So the
// request has to be there without waiting for the event loop.
TEST_CASE("A request is sent together with its connection") {
  const QTemporaryDir folder;
  QLocalServer events;
  REQUIRE(events.listen(folder.filePath(u".socket2.sock"_s)));
  const int server = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  sockaddr_un address{.sun_family = AF_UNIX, .sun_path = {}};
  const QByteArray path = folder.filePath(u".socket.sock"_s).toUtf8();
  REQUIRE(static_cast<std::size_t>(path.size()) < sizeof(address.sun_path));
  std::memcpy(static_cast<char*>(address.sun_path), path.constData(), static_cast<std::size_t>(path.size()));
  REQUIRE(::bind(server, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0);
  REQUIRE(::listen(server, 8) == 0);

  const HyprlandCompositor compositor(folder.path());
  for (const char* expected : {"j/monitors", "j/activewindow"}) {
    pollfd waiting{.fd = server, .events = POLLIN, .revents = 0};
    REQUIRE(::poll(&waiting, 1, 1000) == 1);
    const int connection = ::accept4(server, nullptr, nullptr, SOCK_CLOEXEC);
    std::array<char, 64> text{};
    CHECK(::recv(connection, text.data(), text.size(), MSG_DONTWAIT) > 0);
    CHECK(QByteArray(text.data()) == expected);
    ::close(connection);
  }
  ::close(server);
}
