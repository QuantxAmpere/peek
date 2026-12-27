#include "blocks/ZoomPan.hpp"

#include <QTransform>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace peek;
using Catch::Approx;

namespace {

struct Fixture {
  Fixture() {
    pan.setContent({4'000, 2'000});
    pan.setView({1'000, 1'000});
  }

  void run(int frames = 400) {
    for (int i = 0; i < frames; ++i)
      pan.advance(1.0 / 165);
  }

  // Which place of the content is at a place of the view.
  QPointF under(QPointF at) const {
    const QPointF fromMiddle = at - QPointF(500, 500);
    return pan.center() + (QTransform().rotate(-pan.angle()).map(fromMiddle) / pan.zoom());
  }

  ZoomPan pan;
};

}  // namespace

TEST_CASE("It opens with everything in the window") {
  Fixture f;
  CHECK(f.pan.zoom() == Approx(0.25));
  CHECK(f.pan.center() == QPointF(2'000, 1'000));
  f.pan.setView({2'000, 2'000});
  CHECK(f.pan.zoom() == Approx(0.5));
}

TEST_CASE("Small images are not enlarged, drawings are") {
  Fixture f;
  f.pan.setContent({100, 50});
  CHECK(f.pan.zoom() == 1);
  f.pan.setLargestFit(64);
  CHECK(f.pan.zoom() == Approx(10));
  f.pan.zoomBy(1e9, {500, 500});
  f.run();
  CHECK(f.pan.zoom() == Approx(640));
}

TEST_CASE("The place under the pointer stays there") {
  Fixture f;
  f.pan.zoomTo(1, {500, 500});
  f.run();
  const QPointF pointer(300, 650);
  const QPointF before = f.under(pointer);
  f.pan.zoomBy(3, pointer);
  for (int i = 0; i < 100; ++i) {
    f.run(1);
    REQUIRE(f.under(pointer).x() == Approx(before.x()));
    REQUIRE(f.under(pointer).y() == Approx(before.y()));
  }
  f.run();
  CHECK(f.pan.zoom() == Approx(3));
}

TEST_CASE("The zoom has limits") {
  Fixture f;
  f.pan.zoomBy(1e9, {0, 0});
  f.run();
  CHECK(f.pan.zoom() == Approx(ZoomPan::kLargest));
  f.pan.zoomBy(1e-9, {0, 0});
  f.run();
  CHECK(f.pan.zoom() == Approx(ZoomPan::kSmallest));
}

TEST_CASE("Something huge can be seen as a whole, however small that is") {
  Fixture f;
  f.pan.setContent({100'000, 100'000});
  CHECK(f.pan.zoom() == Approx(0.01));
  f.pan.zoomBy(0.5, {500, 500});
  f.run();
  CHECK(f.pan.zoom() == Approx(0.01));
}

TEST_CASE("It cannot be dragged out of the window") {
  Fixture f;
  f.pan.dragBy({500, 300});
  CHECK(f.pan.center() == QPointF(2'000, 1'000));
  f.pan.zoomTo(1, {500, 500});
  f.run();
  f.pan.dragBy({100'000, -100'000});
  CHECK(f.pan.center().x() == Approx(500));
  CHECK(f.pan.center().y() == Approx(1'500));
}

TEST_CASE("Turning fits it again and keeps the directions of the screen") {
  Fixture f;
  f.pan.turn(1);
  f.run();
  CHECK(f.pan.angle() == Approx(90));
  CHECK(f.pan.zoom() == Approx(0.25));
  f.pan.zoomTo(1, {500, 500});
  f.run();
  // The content follows the pointer down, which is to the right in the content.
  const QPointF before = f.pan.center();
  f.pan.dragBy({0, 100});
  CHECK(f.pan.center().x() == Approx(before.x() - 100));
  CHECK(f.pan.center().y() == Approx(before.y()));
  f.pan.turn(3);
  f.run();
  CHECK(f.pan.angle() == Approx(0).margin(1e-9));
}

TEST_CASE("A held key pans until it is let go") {
  Fixture f;
  f.pan.zoomTo(1, {500, 500});
  f.run();
  f.pan.hold(1, 0);
  f.run(60);
  CHECK(f.pan.center().x() > 2'200);
  f.pan.hold(0, 0);
  f.run();
  const double stopped = f.pan.center().x();
  f.run();
  CHECK(f.pan.center().x() == stopped);
}

TEST_CASE("Without animations everything happens at once") {
  Fixture f;
  f.pan.setProperty("animated", false);
  f.pan.zoomTo(2, {500, 500});
  CHECK(f.pan.zoom() == Approx(2));
  f.pan.turn(-1);
  CHECK(f.pan.angle() == Approx(-90));
}
