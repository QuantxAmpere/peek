#include "blocks/Scroller.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>

using namespace peek;
using Catch::Approx;

namespace {

constexpr double kFrame = 1.0 / 165;

struct Fixture {
  Fixture() {
    scroller.setContent(10'000);
    scroller.setView(1'000);
  }

  void run(double seconds) {
    const int frames = static_cast<int>(std::ceil(seconds / kFrame));
    for (int frame = 0; frame < frames; ++frame)
      scroller.advance(kFrame);
  }

  Scroller scroller;
};

}  // namespace

TEST_CASE("A new size of the content does not stop the motion") {
  Scroller scroller;
  scroller.setView(100);
  scroller.setContent(10'000);
  scroller.jumpTo(1'000);
  scroller.glideTo(2'000);
  scroller.advance(0.01);
  const double before = scroller.position();
  scroller.transform(2, 50, 20'000);
  CHECK(scroller.position() == Catch::Approx((before * 2) + 50));
  CHECK(scroller.isMoving());
  for (int i = 0; i < 300; ++i)
    scroller.advance(0.01);
  CHECK(scroller.position() == Catch::Approx(4'050));
}

TEST_CASE("Wheel steps add up and arrive") {
  Fixture fixture;
  for (int i = 0; i < 3; ++i)
    fixture.scroller.wheel(-120, 0, Qt::NoScrollPhase);
  fixture.run(kFrame);
  CHECK(fixture.scroller.position() > 0);
  CHECK(fixture.scroller.position() < 270);
  fixture.run(1);
  CHECK(fixture.scroller.position() == 270);
  CHECK_FALSE(fixture.scroller.isMoving());
}

TEST_CASE("The ends stop everything") {
  Fixture fixture;
  fixture.scroller.wheel(12'000, 0, Qt::NoScrollPhase);
  CHECK_FALSE(fixture.scroller.isMoving());
  fixture.scroller.jumpTo(8'990);
  fixture.scroller.hold(1);
  fixture.run(0.5);
  CHECK(fixture.scroller.position() == 9'000);
  fixture.scroller.setContent(500);
  CHECK(fixture.scroller.position() == 0);
}

TEST_CASE("Fingers are followed exactly, then it glides on") {
  Fixture fixture;
  for (int i = 0; i < 30; ++i) {
    fixture.scroller.wheel(0, -10, Qt::ScrollUpdate);
    fixture.scroller.advance(kFrame);
  }
  CHECK(fixture.scroller.position() == Approx(300));
  fixture.scroller.wheel(0, 0, Qt::ScrollEnd);
  fixture.run(3);
  // Velocity times the time constant.
  CHECK(fixture.scroller.position() == Approx(300 + 10 * 165 * 0.325).epsilon(0.05));
  CHECK_FALSE(fixture.scroller.isMoving());
}

TEST_CASE("Resting fingers do not keep the window drawing") {
  Fixture fixture;
  fixture.scroller.wheel(0, -10, Qt::ScrollUpdate);
  fixture.run(1);
  CHECK_FALSE(fixture.scroller.isMoving());
}

TEST_CASE("A short press of a key moves a fixed distance") {
  Fixture fixture;
  fixture.scroller.hold(1);
  fixture.run(0.02);
  fixture.scroller.hold(0);
  fixture.run(1);
  CHECK(fixture.scroller.position() == Approx(60));
}

TEST_CASE("A held key moves at a steady speed and stops soon") {
  Fixture fixture;
  fixture.scroller.hold(1);
  fixture.run(1);
  const double before = fixture.scroller.position();
  fixture.run(1);
  CHECK(fixture.scroller.position() - before == Approx(1'800).epsilon(0.02));
  fixture.scroller.hold(0);
  fixture.run(0.1);
  CHECK_FALSE(fixture.scroller.isMoving());
}

TEST_CASE("Far away is a jump, a page is not") {
  Fixture fixture;
  fixture.scroller.toEnd();
  CHECK(fixture.scroller.position() == 9'000);
  fixture.scroller.scrollViews(-0.9);
  CHECK(fixture.scroller.position() == 9'000);
  fixture.run(1);
  CHECK(fixture.scroller.position() == Approx(8'100));
}
