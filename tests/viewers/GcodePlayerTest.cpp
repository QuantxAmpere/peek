#include <QFile>
#include <QUrl>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <memory>

#include "TestContext.hpp"
#include "Wait.hpp"
#include "viewers/gcode/GcodePlayer.hpp"

using namespace peek;
using Catch::Approx;
using Qt::StringLiterals::operator""_s;

namespace {

// Three layers of two lines each.
constexpr auto kPrint = R"(;LAYER_CHANGE
;TYPE:Outer wall
M83
G1 X0 Y0 Z0.2 F6000
G1 X60 E2 F1200
G1 Y60 E2
;LAYER_CHANGE
G1 X0 Y0 Z0.4 F6000
G1 X60 E2 F1200
G1 Y60 E2
;LAYER_CHANGE
G1 X0 Y0 Z0.6 F6000
G1 X60 E2 F1200
G1 Y60 E2
; estimated printing time (normal mode) = 1m 0s
)";

struct Print {
  TestContext test;
  std::unique_ptr<GcodeDocument> document;
  GcodePlayer player;

  explicit Print(bool isAnimated) {
    QFile file(test.folder.filePath(u"a.gcode"_s));
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(kPrint);
    file.close();
    player.setProperty("animated", isAnimated);
    document = std::make_unique<GcodeDocument>(probeFile(QUrl::fromLocalFile(file.fileName()).toEncoded()), test.context());
    player.setGcode(document.get());
    document->load(JobPriority::kInteractive);
    REQUIRE(test::waitFor([&] { return document->stage() == Document::Stage::kReady; }));
  }

  double seconds() const { return static_cast<double>(document->model()->seconds); }
};

}  // namespace

TEST_CASE("Without animations all of the print is there at once") {
  const Print print(false);
  CHECK(print.player.isAtEnd());
  CHECK(print.player.layer() == 2);
  CHECK(print.player.part() == Approx(1));
}

TEST_CASE("A print builds itself, however long it takes") {
  Print print(true);
  CHECK(print.player.isBuilding());
  CHECK(print.player.time() == 0);
  print.player.advance(GcodePlayer::kBuilding / 2);
  CHECK(print.player.time() == Approx(print.seconds() / 2).epsilon(0.01));
  print.player.advance(GcodePlayer::kBuilding);
  CHECK(print.player.isAtEnd());
  CHECK(!print.player.isBuilding());
}

TEST_CASE("A print builds itself again, up to where it was") {
  Print print(true);
  GcodePlayer& player = print.player;
  player.finish();
  player.replay();
  CHECK(player.isBuilding());
  CHECK(player.time() == 0);
  player.advance(GcodePlayer::kBuilding);
  CHECK(player.isAtEnd());

  player.setLayer(1);
  const double there = player.time();
  player.replay();
  player.advance(GcodePlayer::kBuilding / 2);
  CHECK(player.time() == Approx(there / 2).epsilon(0.01));
  // Before it is done.
  player.replay();
  CHECK(player.time() == 0);
  player.advance(GcodePlayer::kBuilding);
  CHECK(!player.isBuilding());
  CHECK(player.time() == Approx(there));

  player.setProperty("animated", false);
  player.replay();
  CHECK(!player.isBuilding());
  CHECK(player.time() == Approx(there));
}

TEST_CASE("Layers and moves follow the sliders") {
  Print print(true);
  GcodePlayer& player = print.player;
  player.setLayer(1);
  CHECK(!player.isBuilding());
  CHECK(player.layer() == 1);
  CHECK(player.part() == Approx(1));
  player.setPart(0.5);
  CHECK(player.layer() == 1);
  CHECK(player.part() == Approx(0.5));
  player.setPart(0);
  CHECK(player.layer() == 1);

  player.setLowest(2);
  CHECK(player.lowest() == 2);
  CHECK(player.layer() == 2);
  player.setLayer(0);
  CHECK(player.lowest() == 0);
  player.setLayer(99);
  CHECK(player.isAtEnd());
}

TEST_CASE("Single moves, across layers and up to both ends") {
  Print print(false);
  GcodePlayer& player = print.player;
  const auto line = [&](std::size_t index) { return static_cast<double>(print.document->model()->chunks.front()->lines.at(index).end()); };
  player.stepMove(-1);
  CHECK(player.time() == Approx(line(4)));
  player.stepMove(-1);
  CHECK(player.time() == Approx(line(3)));
  CHECK(player.layer() == 1);
  player.setPart(0.9);
  player.stepMove(1);  // only the rest of the line
  CHECK(player.time() == Approx(line(3)));
  player.stepMove(-100);
  CHECK(player.time() == Approx(line(0)));
  player.stepMove(100);
  CHECK(player.time() == Approx(line(5)));
}

TEST_CASE("Playing") {
  Print print(false);
  GcodePlayer& player = print.player;
  player.toggle();
  CHECK(player.isPlaying());
  CHECK(player.layer() == 0);
  player.advance(GcodePlayer::kWhole / 2);
  CHECK(player.time() == Approx(print.seconds() / 2).epsilon(0.05));
  // It goes on from where the slider was put.
  player.setLayer(2);
  CHECK(player.isPlaying());
  CHECK(player.layer() == 2);
  CHECK(player.part() < 0.01);
  player.advance(GcodePlayer::kWhole);
  CHECK(!player.isPlaying());
  CHECK(player.isAtEnd());

  // In the time of the slicer, who says that it takes one minute.
  player.toggle();
  player.setRate(10);
  const double before = player.time();
  player.advance(3);
  CHECK(player.time() - before == Approx(print.seconds() / 2).epsilon(0.01));
}

TEST_CASE("The nozzle is at the end of the last line") {
  Print print(false);
  print.player.setLayer(0);
  const auto nozzle = print.player.nozzle();
  REQUIRE(nozzle.has_value());
  CHECK(nozzle->x() == Approx(60));
  CHECK(nozzle->y() == Approx(60));
}
