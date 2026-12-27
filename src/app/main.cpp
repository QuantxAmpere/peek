#include <QCoreApplication>
#include <QImageReader>
#include <QQuickWindow>
#include <span>
#include <string_view>

#include "app/Application.hpp"
#include "app/Bench.hpp"
#include "app/CommandLine.hpp"
#include "app/Daemon.hpp"

namespace {

using Qt::StringLiterals::operator""_s;

constexpr int kMostMegabytes = 2048;  // for one decoded image

// Everything that shows a window. Another file with --bench.
int runWindow(int argc, char** argv, const QByteArray& benchName, const QByteArray& benchUri) {
  // OpenGL, because mpv needs it and its first frame comes sooner than Vulkan's.
  QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
  const peek::Application app(argc, argv);
  QGuiApplication::setApplicationName(u"peek"_s);
  QGuiApplication::setDesktopFileName(u"peek"_s);  // the application id on Wayland
  QGuiApplication::setQuitOnLastWindowClosed(false);
  QImageReader::setAllocationLimit(kMostMegabytes);
  peek::Daemon daemon;
  if (!benchUri.isEmpty()) {
    daemon.startAlone();
    peek::Bench bench(daemon, benchName, benchUri);
    bench.start();
    return QGuiApplication::exec();
  }
  if (const auto started = daemon.start(); !started) {
    qCritical("peek: %s", qPrintable(started.error().detail));
    return 1;
  }
  return QGuiApplication::exec();
}

}  // namespace

int main(int argc, char** argv) {
  const std::span arguments(argv, static_cast<std::size_t>(argc));
  if (argc == 2 && arguments[1] == std::string_view("--daemon")) return runWindow(argc, argv, {}, {});
  if (argc == 4 && arguments[1] == std::string_view("--bench")) {
    if (peek::benchNames().contains(arguments[2]))
      return runWindow(argc, argv, arguments[2], peek::uriOf(arguments[3]));
  }
  const QCoreApplication app(argc, argv);  // no window system: this has to be over in a few milliseconds
  return peek::runCommandLine(QByteArrayList(arguments.begin() + 1, arguments.end()));
}
