#include "app/CommandLine.hpp"

#include <QTextStream>
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <system_error>

#include "core/FileUri.hpp"
#include "core/Paths.hpp"
#include "core/Trace.hpp"
#include "ipc/Client.hpp"
#include "ipc/Protocol.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;
using std::chrono_literals::operator""s;

constexpr auto kUsage = R"(usage: peek <file>...     preview files
       peek --daemon      run in the background and wait for files
       peek --state       print what the daemon shows, as JSON
       peek --quit        end the daemon
       peek --bench <image-zoom|pdf-scroll|text-scroll|video-scrub> <file>
)"_L1;

int fail(const QString& text) {
  QTextStream(stderr) << "peek: "_L1 << text << '\n';
  return 1;
}

int preview(const QByteArrayList& files) {
  ipc::Preview message{.view = {}, .uris = {}, .timeNs = monotonicNs()};
  for (const QByteArray& file : files)
    message.uris.append(uriOf(file));
  const QByteArray line = ipc::encode(message);
  if (ipc::send(paths::socket(), line)) return 0;
  if (!ipc::startDaemon(paths::socket(), 5s)) return fail(u"the daemon does not start"_s);
  const auto sent = ipc::send(paths::socket(), line);
  return sent ? 0 : fail(sent.error().detail);
}

}  // namespace

QByteArray uriOf(const QByteArray& argument) {
  const qsizetype scheme = argument.indexOf("://");
  const bool isUri =
      scheme > 0 && std::ranges::all_of(argument.first(scheme), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.';
      });
  if (isUri) return argument;
  std::error_code ignored;
  const std::filesystem::path path =
      std::filesystem::absolute(argument.toStdString(), ignored).lexically_normal();
  QByteArray bytes = QByteArray::fromStdString(path.string());
  if (bytes.size() > 1 && bytes.endsWith('/')) bytes.chop(1);
  return uriFromPath(bytes);
}

int runCommandLine(const QByteArrayList& arguments) {
  const QByteArray first = arguments.value(0);
  if (first == "--state") {
    const auto state = ipc::ask(paths::socket(), ipc::encodeCommand("state"_L1));
    if (!state) return fail(u"no daemon is running"_s);
    QTextStream(stdout) << *state;
    return 0;
  }
  if (first == "--quit") {
    return ipc::send(paths::socket(), ipc::encodeCommand("quit"_L1)) ? 0 : fail(u"no daemon is running"_s);
  }
  if (first == "--version") {
    QTextStream(stdout) << "peek "_L1 << QLatin1StringView(PEEK_VERSION) << '\n';
    return 0;
  }
  const bool isFile = !first.isEmpty() && (first == "--" || !first.startsWith("--"));
  if (!isFile) {
    QTextStream(first == "--help" ? stdout : stderr) << kUsage;
    return first == "--help" ? 0 : 2;
  }
  const QByteArrayList files = first == "--" ? arguments.sliced(1) : arguments;
  return files.isEmpty() ? 2 : preview(files);
}

}  // namespace peek
