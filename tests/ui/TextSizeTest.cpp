#include "ui/TextSize.hpp"

#include <QTemporaryDir>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <memory>

using namespace peek;
using Catch::Approx;
using Qt::StringLiterals::operator""_s;

namespace {

// Everything that is there while peek runs. Starting again reads the files.
struct Run {
  explicit Run(const QTemporaryDir& folder)
      : settings(jobs, folder.filePath(u"settings.json"_s)), memory(jobs, folder.filePath(u"state.json"_s)) {}

  JobPool jobs;
  Settings settings;
  JsonFile memory;
  TextSize text{TextSize::Kind::kText, settings, memory};
  TextSize binary{TextSize::Kind::kBinary, settings, memory};
};

}  // namespace

TEST_CASE("Text and bytes have their own size") {
  const QTemporaryDir folder;
  Run run(folder);
  run.settings.setTextSize(15);
  run.settings.setBinaryTextSize(20);
  CHECK(run.text.pixels() == 15);
  CHECK(run.binary.pixels() == 20);
  run.binary.zoomBy(1);
  CHECK(run.text.pixels() == 15);
  CHECK(run.binary.pixels() == Approx(22));
  CHECK(run.binary.zoom() == Approx(1.1));
  run.binary.reset();
  CHECK(run.binary.pixels() == 20);
}

TEST_CASE("A zoomed size stays, also after a restart") {
  const QTemporaryDir folder;
  auto run = std::make_unique<Run>(folder);
  run->text.zoomBy(3);
  const double zoomed = run->text.pixels();
  run->text.nextFile();
  CHECK(run->text.pixels() == zoomed);
  run.reset();  // writes what is new
  run = std::make_unique<Run>(folder);
  CHECK(run->text.pixels() == Approx(zoomed));
  CHECK(run->binary.pixels() == 13);
  run->text.reset();
  run.reset();  // writes what is new
  run = std::make_unique<Run>(folder);
  CHECK(run->text.pixels() == 13);
}

TEST_CASE("Unless it is not to be remembered") {
  const QTemporaryDir folder;
  auto run = std::make_unique<Run>(folder);
  run->text.zoomBy(3);
  run->settings.setRememberZoom(false);
  CHECK(run->text.pixels() > 13);  // for this file
  run->text.nextFile();
  CHECK(run->text.pixels() == 13);
  run->text.zoomBy(3);
  run.reset();  // writes what is new
  run = std::make_unique<Run>(folder);
  CHECK(run->text.pixels() == 13);
}

TEST_CASE("A new size in the settings counts at once") {
  const QTemporaryDir folder;
  Run run(folder);
  run.text.zoomBy(5);
  run.settings.setTextSize(16);
  CHECK(run.text.pixels() == 16);
}

TEST_CASE("Text sizes have limits") {
  const QTemporaryDir folder;
  Run run(folder);
  run.text.zoomBy(100);
  CHECK(run.text.pixels() == 48);
  run.text.zoomBy(-100);
  CHECK(run.text.pixels() == 6);
}
