#include "ipc/Server.hpp"

#include <QFileInfo>
#include <QLocalSocket>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>

#include "Wait.hpp"

using namespace peek;
using namespace peek::ipc;
using Qt::StringLiterals::operator""_s;

namespace {

const QByteArray kHello = encode(Hello{.fromThunar = true, .version = kVersion});

struct Fixture {
  Fixture() {
    REQUIRE(server.listen(path));
    QObject::connect(&server, &Server::selectionChanged, [this](ViewId view, const QList<QByteArray>& uris, Place place) {
      lastView = view;
      lastPlace = place;
      selections.append(uris);
    });
    QObject::connect(&server, &Server::clientGone, [this] { ++gone; });
    socket.connectToServer(path);
  }

  QTemporaryDir folder;
  QString path = folder.filePath(u"run/socket"_s);
  Server server;
  QLocalSocket socket;
  ViewId lastView;
  Place lastPlace;
  QList<QList<QByteArray>> selections;
  int gone = 0;
};

}  // namespace

TEST_CASE("The socket belongs to the user alone") {
  const Fixture fixture;
  constexpr auto kOthers = QFileDevice::ReadGroup | QFileDevice::ExeGroup | QFileDevice::ReadOther | QFileDevice::ExeOther;
  CHECK_FALSE(QFileInfo(QFileInfo(fixture.path).path()).permissions().testAnyFlags(kOthers));
}

TEST_CASE("Messages go both ways") {
  Fixture fixture;
  fixture.socket.write(kHello + R"({"type":"selection","view":3,"uris":["file:///a"],"index":3,"count":13})" + '\n');
  REQUIRE(test::waitFor([&] { return !fixture.selections.isEmpty(); }));
  CHECK(fixture.lastView.view == 3);
  CHECK(fixture.lastPlace == Place{.index = 3, .count = 13});
  fixture.server.sendMove(fixture.lastView, {.dx = 1, .wrap = true});
  REQUIRE(test::waitFor([&] { return fixture.socket.canReadLine(); }));
  CHECK(fixture.socket.readLine() == encodeMove(3, {.dx = 1, .wrap = true}));
}

TEST_CASE("Without a fitting hello the connection ends") {
  Fixture fixture;
  QByteArray first;
  SECTION("none") {
    first = "{\"type\":\"selection\",\"view\":3,\"uris\":[]}\n";
  }
  SECTION("another version") {
    first = encode(Hello{.fromThunar = true, .version = 99});
  }
  SECTION("endless line") {
    first = QByteArray(kMaxLine + 1, 'x');
  }
  fixture.socket.write(first);
  CHECK(test::waitFor([&] { return fixture.gone == 1; }));
  CHECK(fixture.selections.isEmpty());
}

TEST_CASE("There is only one daemon") {
  const Fixture fixture;
  Server second;
  CHECK_FALSE(second.listen(fixture.path));
}
