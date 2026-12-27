// peek-worker <job> <uri> <output>: converts one file, in a process of its own because the libraries for it
// may crash or hang.

#include <sys/prctl.h>
#include <sys/resource.h>
#include <QCoreApplication>
#include <QFileInfo>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <new>

#include "core/FileUri.hpp"
#include "mesh/MeshFile.hpp"
#include "worker/AssimpReader.hpp"
#include "worker/CadConverter.hpp"
#include "worker/Output.hpp"
#include "worker/ThreeMfReader.hpp"

namespace {

using Qt::StringLiterals::operator""_s;

constexpr rlim_t kMostSeconds = 120;
constexpr rlim_t kMostSecondsOfCad = 900;  // of all processors together, and it uses all of them

// A bad file must not take the computer with it.
void limitItself(rlim_t seconds) {
  const rlimit time{.rlim_cur = seconds, .rlim_max = seconds};
  ::setrlimit(RLIMIT_CPU, &time);
  const rlimit cores{.rlim_cur = 0, .rlim_max = 0};
  ::setrlimit(RLIMIT_CORE, &cores);
#if !__has_feature(address_sanitizer)  // which reserves terabytes
  constexpr rlim_t kMostMemory = rlim_t{6} << 30;
  const rlimit memory{.rlim_cur = kMostMemory, .rlim_max = kMostMemory};
  ::setrlimit(RLIMIT_AS, &memory);
#endif
  ::prctl(PR_SET_PDEATHSIG, SIGKILL);
}

int convertMesh(const QByteArray& path, const QString& output) {
  const bool is3mf = QFileInfo(QFile::decodeName(path)).suffix().toLower() == u"3mf";
  const peek::Result<peek::Mesh> mesh = is3mf ? peek::ThreeMfReader::read(path) : peek::readWithAssimp(path);
  if (!mesh) {
    peek::Output::error(mesh.error().detail, mesh.error().kind == peek::Error::Kind::kTooLarge);
    return 1;
  }
  if (!peek::MeshFile::write(output, *mesh)) {
    peek::Output::error(u"The result could not be written."_s);
    return 1;
  }
  peek::Output::done();
  return 0;
}

int convertCad(const QByteArray& path, const QString& output) {
  if (const peek::Result<void> done = peek::CadConverter::convert(path, output); !done) {
    peek::Output::error(done.error().detail, done.error().kind == peek::Error::Kind::kTooLarge);
    return 1;
  }
  peek::Output::done();
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  const QCoreApplication application(argc, argv);
  const QStringList arguments = QCoreApplication::arguments();
  if (arguments.size() != 4) return 2;
  const bool isCad = arguments[1] == u"step";
  limitItself(isCad ? kMostSecondsOfCad : kMostSeconds);
  const std::optional<QByteArray> path = peek::pathFromUri(arguments[2].toLatin1());
  if (!path) return 2;
  try {
    // Without cleaning up: that takes longer for large models, and OpenCASCADE leaves something behind
    // anyway.
    if (isCad) std::_Exit(convertCad(*path, arguments[3]));
    if (arguments[1] == u"mesh") return convertMesh(*path, arguments[3]);
  } catch (const std::bad_alloc&) {
    peek::Output::error(u"It needs too much memory."_s, true);
    return 1;
  } catch (const std::exception& problem) {
    peek::Output::error(QString::fromUtf8(problem.what()));
    return 1;
  }
  return 2;
}
