// Runs the tests of one folder. Without a display, but with an event loop, images and fonts.
#include <QGuiApplication>
#include <QStandardPaths>
#include <catch2/catch_session.hpp>

int main(int argc, char** argv) {
  qputenv("QT_QPA_PLATFORM", "offscreen");
  qunsetenv("QT_QPA_PLATFORMTHEME");
  QStandardPaths::setTestModeEnabled(true);  // away from the real settings
  int qtArgc = 1;
  const QGuiApplication app(qtArgc, argv);
  return Catch::Session().run(argc, argv);
}
