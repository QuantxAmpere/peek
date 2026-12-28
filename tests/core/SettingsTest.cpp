#include "core/Settings.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>

#include "Wait.hpp"

using namespace peek;
using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

namespace {

void write(const QString& path, const QByteArray& content) {
  QFile file(path);
  REQUIRE(file.open(QIODevice::WriteOnly));
  file.write(content);
}

QJsonObject read(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

}  // namespace

TEST_CASE("Missing and broken settings are the defaults") {
  const QTemporaryDir folder;
  const QString path = folder.filePath(u"settings.json"_s);
  JobPool jobs;
  SECTION("missing") {}
  SECTION("not JSON") {
    write(path, "{broken");
  }
  SECTION("wrong types") {
    write(path, R"({"focusAfterOpen": 3, "animations": "no", "stepAnimation": "spin", "terminal": "", "textSize": "large", "binaryTextSize": null, "rememberZoom": 1})");
  }
  const Settings settings(jobs, path);
  CHECK(settings.focusAfterOpen() == u"program"_s);
  CHECK(settings.animations());
  CHECK(settings.stepAnimation() == u"points"_s);
  CHECK(settings.terminal() == u"kitty --single-instance"_s);
  CHECK(settings.textSize() == 13);
  CHECK(settings.binaryTextSize() == 13);
  CHECK(settings.rememberZoom());
}

TEST_CASE("Text sizes have limits") {
  const QTemporaryDir folder;
  const QString path = folder.filePath(u"settings.json"_s);
  write(path, R"({"textSize": 1000, "binaryTextSize": -3})");
  JobPool jobs;
  const Settings settings(jobs, path);
  CHECK(settings.textSize() == 48);
  CHECK(settings.binaryTextSize() == 6);
}

TEST_CASE("Saving keeps what peek does not know") {
  const QTemporaryDir folder;
  const QString path = folder.filePath(u"settings.json"_s);
  write(path, R"({"future": [1, 2]})");
  JobPool jobs;
  Settings settings(jobs, path);
  settings.setFocusAfterOpen(u"thunar"_s);
  REQUIRE(test::waitFor([&] { return read(path).value("focusAfterOpen"_L1).toString() == "thunar"_L1; }));
  CHECK(read(path).value("future"_L1).toArray().size() == 2);
}

TEST_CASE("The last change is written even if the program ends right after it") {
  const QTemporaryDir folder;
  const QString path = folder.filePath(u"settings.json"_s);
  JobPool jobs;
  Settings(jobs, path).setAnimations(false);
  CHECK(read(path).value("animations"_L1) == QJsonValue(false));
}

TEST_CASE("Changes from outside are picked up") {
  const QTemporaryDir folder;
  const QString path = folder.filePath(u"settings.json"_s);
  JobPool jobs;
  const Settings settings(jobs, path);
  write(path, R"({"focusAfterOpen": "thunar", "stepAnimation": "plane"})");
  CHECK(test::waitFor([&] { return settings.focusAfterOpen() == u"thunar"_s; }));
  CHECK(settings.stepAnimation() == u"plane"_s);
}
