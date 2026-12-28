#include "shell/Launcher.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

FileInfo file() {
  FileInfo info;
  info.path = "/tmp/a b.txt";
  info.uri = "file:///tmp/a%20b.txt";
  return info;
}

QByteArrayList expand(const char* exec) {
  return launcher::expandExec(exec, file(), u"The Editor"_s);
}

}  // namespace

TEST_CASE("Exec lines get the file") {
  CHECK(expand("nvim %F") == QByteArrayList{"nvim", "/tmp/a b.txt"});
  CHECK(expand("app --open=%u") == QByteArrayList{"app", "--open=file:///tmp/a%20b.txt"});
  CHECK(expand("app") == QByteArrayList{"app", "/tmp/a b.txt"});
  CHECK(expand("app %i --name %c 100%% %f") == QByteArrayList{"app", "--name", "The Editor", "100%", "/tmp/a b.txt"});
  CHECK(expand(R"(sh -c "echo \"hi there\"" %f)") == QByteArrayList{"sh", "-c", "echo \"hi there\"", "/tmp/a b.txt"});
  CHECK(expand("broken 'quote").isEmpty());
}

TEST_CASE("The terminal comes first") {
  CHECK(launcher::inTerminal(u"kitty --single-instance"_s, {"nvim", "a b"}) == QByteArrayList{"kitty", "--single-instance", "nvim", "a b"});
}

TEST_CASE("Programs do not get the plugins of peek") {
  QProcessEnvironment environment;
  environment.insert(u"QT_PLUGIN_PATH"_s, u"/nix/store/x-qtbase/lib/qt-6/plugins:/run/current-system/sw/lib/qt-6/plugins"_s);
  environment.insert(u"QML_IMPORT_PATH"_s, u"/nix/store/x"_s);
  environment.insert(u"GSETTINGS_SCHEMA_DIR"_s, u"/nix/store/x-schemas"_s);
  environment.insert(u"HOME"_s, u"/home/x"_s);
  const QProcessEnvironment clean = launcher::cleanEnvironment(environment);
  CHECK(clean.value(u"QT_PLUGIN_PATH"_s) == u"/run/current-system/sw/lib/qt-6/plugins"_s);
  CHECK_FALSE(clean.contains(u"QML_IMPORT_PATH"_s));
  CHECK_FALSE(clean.contains(u"GSETTINGS_SCHEMA_DIR"_s));
  CHECK(clean.value(u"HOME"_s) == u"/home/x"_s);
}
