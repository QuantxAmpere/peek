#include "ipc/Client.hpp"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QLocalSocket>
#include <QProcess>
#include <QThread>

#include "ipc/Protocol.hpp"

namespace peek::ipc {
namespace {

using Qt::StringLiterals::operator""_s;
using std::chrono_literals::operator""ms;

constexpr auto kPatience = 3000;  // milliseconds

Error problem(const QLocalSocket& socket) {
  return {.kind = Error::Kind::kInternal, .detail = socket.errorString()};
}

Result<void> sendOn(QLocalSocket& socket, const QString& path, const QByteArray& message) {
  socket.connectToServer(path);
  if (!socket.waitForConnected(kPatience)) return std::unexpected(problem(socket));
  socket.write(encode(Hello{.fromThunar = false, .version = kVersion}) + message);
  while (socket.bytesToWrite() > 0) {
    if (!socket.waitForBytesWritten(kPatience)) return std::unexpected(problem(socket));
  }
  return {};
}

bool answers(const QString& path) {
  QLocalSocket socket;
  socket.connectToServer(path);
  return socket.waitForConnected(kPatience);
}

}  // namespace

Result<void> send(const QString& socketPath, const QByteArray& message) {
  QLocalSocket socket;
  if (auto sent = sendOn(socket, socketPath, message); !sent) return sent;
  socket.disconnectFromServer();
  if (socket.state() != QLocalSocket::UnconnectedState) socket.waitForDisconnected(kPatience);
  return {};
}

Result<QByteArray> ask(const QString& socketPath, const QByteArray& message) {
  QLocalSocket socket;
  if (auto sent = sendOn(socket, socketPath, message); !sent) return std::unexpected(sent.error());
  while (!socket.canReadLine()) {
    if (!socket.waitForReadyRead(kPatience)) return std::unexpected(problem(socket));
  }
  return socket.readLine();
}

bool startDaemon(const QString& socketPath, std::chrono::milliseconds patience) {
  const QStringList service = {u"--user"_s, u"start"_s, u"peek.service"_s};
  QProcess systemctl;
  systemctl.setStandardErrorFile(QProcess::nullDevice());
  systemctl.start(u"systemctl"_s, service);
  const bool started = systemctl.waitForFinished(kPatience) &&
                       systemctl.exitStatus() == QProcess::NormalExit && systemctl.exitCode() == 0;
  if (!started && !QProcess::startDetached(QCoreApplication::applicationFilePath(), {u"--daemon"_s}))
    return false;

  const QDeadlineTimer deadline(patience);
  while (!deadline.hasExpired()) {
    if (answers(socketPath)) return true;
    QThread::sleep(20ms);
  }
  return false;
}

}  // namespace peek::ipc
