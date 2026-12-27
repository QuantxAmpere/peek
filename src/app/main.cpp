#include <malloc.h>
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

constexpr int kMostArenas = 4;
constexpr int kLargeBlock = 4 << 20;  // comes straight from the system and goes back there at once
constexpr int kMostUnused = 4 << 20;  // at the end of an arena
constexpr int kMostMegabytes = 2048;  // for one decoded image

// Everything that shows a window. Another file with --bench.
int runWindow(int argc, char** argv, const QByteArray& benchName, const QByteArray& benchUri) {
  // OpenGL, because mpv needs it and its first frame comes sooner than Vulkan's.
  QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
  // Videos are drawn in a context of their own.
  QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
  // Every thread would get a pile of free memory of its own, and little of it ever goes back to the system.
  mallopt(M_ARENA_MAX, kMostArenas);
  // Else glibc raises both limits by itself, and keeps up to 64 MB per arena that even malloc_trim does not
  // touch.
  mallopt(M_MMAP_THRESHOLD, kLargeBlock);
  mallopt(M_TRIM_THRESHOLD, kMostUnused);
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
