#include <QVector4D>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>

#include "scene/OrbitCamera.hpp"

using namespace peek;
using Catch::Approx;

namespace {

constexpr Bounds kBox = {.low = {100, 100, 0}, .high = {150, 180, 30}};

// Where a point is in the view, in pixels.
QPointF seen(const OrbitCamera& camera, QVector3D point) {
  const QVector4D at = camera.matrix() * QVector4D(point, 1);
  CHECK(at.w() > 0);
  return {(static_cast<double>(at.x() / at.w()) + 1) / 2 * camera.view().width(),
          (1 - static_cast<double>(at.y() / at.w())) / 2 * camera.view().height()};
}

void wait(OrbitCamera& camera) {
  for (int i = 0; i < 400; ++i)
    camera.advance(0.006);
}

}  // namespace

TEST_CASE("All of the model is in the view, and not smaller than needed") {
  for (const QSizeF view : {QSizeF(1600, 900), QSizeF(500, 1200)}) {
    OrbitCamera camera;
    camera.setView(view);
    camera.setBounds(kBox);
    double nearest = 1e9;
    for (unsigned int i = 0; i < 8; ++i) {
      const QPointF at = seen(camera, {(i & 1U) != 0 ? 150.0F : 100.0F, (i & 2U) != 0 ? 180.0F : 100.0F,
                                       (i & 4U) != 0 ? 30.0F : 0.0F});
      nearest = std::min({nearest, at.x(), at.y(), view.width() - at.x(), view.height() - at.y()});
    }
    CHECK(nearest == Approx(0).margin(0.5));
    CHECK(camera.zoom() == Approx(1));
  }
}

TEST_CASE("What is under the pointer stays there while zooming") {
  OrbitCamera camera;
  camera.setView({1600, 900});
  camera.setBounds(kBox);
  // A point at the depth of the target.
  const QVector3D point = camera.target() + camera.right() * 12 + camera.up() * 7;
  const QPointF before = seen(camera, point);
  camera.zoomBy(3, before);
  wait(camera);
  const QPointF after = seen(camera, point);
  CHECK(after.x() == Approx(before.x()).margin(0.5));
  CHECK(after.y() == Approx(before.y()).margin(0.5));
  CHECK(camera.zoom() == Approx(3).epsilon(0.01));
}

TEST_CASE("The camera never turns over and never gets lost") {
  OrbitCamera camera;
  camera.setView({1600, 900});
  camera.setBounds(kBox);
  camera.turnBy({0, 10'000});
  CHECK(camera.pitch() < 90);
  CHECK(camera.up().z() > 0);
  camera.turnBy({0, -20'000});
  CHECK(camera.pitch() > -90);
  for (int i = 0; i < 100; ++i)
    camera.panBy({500, 0});
  CHECK((camera.target() - kBox.center()).length() <= Approx(kBox.radius() * 2));
  for (int i = 0; i < 100; ++i)
    camera.zoomBy(2, {800, 450});
  wait(camera);
  CHECK(camera.distance() > 0);
}

TEST_CASE("It comes to rest within 400 ms after letting go") {
  OrbitCamera camera;
  camera.setView({1600, 900});
  camera.setBounds(kBox);
  camera.letGo({1000, 0});
  camera.advance(0.4);
  const double yaw = camera.yaw();
  CHECK(yaw < OrbitCamera::kFirstYaw - 1);
  camera.advance(1);
  CHECK(camera.yaw() == Approx(yaw).margin(1));
}

TEST_CASE("Resetting takes the short way back") {
  OrbitCamera camera;
  camera.setView({1600, 900});
  camera.setBounds(kBox);
  camera.turnBy({-2000, 100});
  camera.panBy({100, 50});
  const double before = camera.yaw();
  camera.reset();
  wait(camera);
  CHECK(std::abs(camera.yaw() - before) <= 180);
  CHECK(std::fmod(camera.yaw() - OrbitCamera::kFirstYaw, 360) == Approx(0).margin(0.01));
  CHECK((camera.target() - kBox.center()).length() < 0.01F);
  CHECK(camera.zoom() == Approx(1).epsilon(0.001));
}
