#include "ipc/Server.hpp"

#include <QDir>
#include <QFileInfo>
#include <QLocalSocket>
#include <variant>

namespace peek::ipc {
namespace {

using Qt::StringLiterals::operator""_s;

template <typename... Handlers>
struct Overloaded : Handlers... {
  using Handlers::operator()...;
};

}  // namespace

Server::Server(QObject* parent) : QObject(parent) {
  connect(&server_, &QLocalServer::newConnection, this, &Server::accept);
}

Server::~Server() {
  // The sockets say goodbye while they are deleted, when nobody is left to listen.
  for (const Client& client : std::as_const(clients_))
    client.socket->disconnect(this);
}

Result<void> Server::listen(const QString& path) {
  const QString folder = QFileInfo(path).path();
  constexpr auto kOnlyUser = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner;
  if (!QDir().mkpath(folder) || !QFile::setPermissions(folder, kOnlyUser)) {
    return std::unexpected(Error{.kind = Error::Kind::kNoPermission, .detail = folder});
  }
  // Two daemons that start at the same moment must not take the socket away from each other.
  lock_ = std::make_unique<QLockFile>(path + u".lock"_s);
  lock_->setStaleLockTime(0);  // only stale when its process is gone
  if (!lock_->tryLock(0)) {
    return std::unexpected(Error{.kind = Error::Kind::kInternal, .detail = u"peek is running already"_s});
  }
  QLocalServer::removeServer(path);
  if (!server_.listen(path)) {
    return std::unexpected(Error{.kind = Error::Kind::kInternal, .detail = server_.errorString()});
  }
  return {};
}

void Server::sendMove(ViewId view, int dx, int dy) {
  send(view.client, encodeMove(view.view, dx, dy));
}

void Server::sendEnter(ViewId view, const QByteArray& uri) {
  send(view.client, encodeEnter(view.view, uri));
}

void Server::sendForWindow(QLatin1StringView type, ViewId view) {
  send(view.client, encodeForWindow(type, view.view));
}

void Server::accept() {
  while (QLocalSocket* socket = server_.nextPendingConnection()) {
    const std::uint64_t id = nextId_++;
    clients_.insert(id, Client{.socket = socket, .reader = {}, .greeted = false});
    connect(socket, &QLocalSocket::readyRead, this, [this, id] { read(id); });
    connect(socket, &QLocalSocket::disconnected, this, [this, id, socket] {
      clients_.remove(id);
      socket->deleteLater();
      Q_EMIT clientGone(id);
    });
    read(id);
  }
}

void Server::read(std::uint64_t id) {
  const auto client = clients_.find(id);
  if (client == clients_.end()) return;
  QLocalSocket* socket = client->socket;
  const auto lines = client->reader.feed(socket->readAll());
  if (!lines) {
    socket->abort();
    return;
  }
  for (const QByteArray& line : *lines) {
    const auto message = parse(line);
    if (message && !handle(id, *message)) {
      socket->disconnectFromServer();
      return;
    }
  }
}

bool Server::handle(std::uint64_t id, const ToDaemon& message) {
  if (const auto* hello = std::get_if<Hello>(&message)) {
    clients_[id].greeted = hello->version == kVersion;
    return clients_[id].greeted;
  }
  if (!clients_.value(id).greeted) return false;
  std::visit(Overloaded{
                 [](const Hello&) {},
                 [&](const Selection& selection) {
                   Q_EMIT selectionChanged({.client = id, .view = selection.view}, selection.uris);
                 },
                 [&](const Preview& preview) {
                   std::optional<ViewId> view;
                   if (preview.view) view = ViewId{.client = id, .view = *preview.view};
                   Q_EMIT previewRequested(view, preview.uris, preview.timeNs);
                 },
                 [&](const Gone& gone) { Q_EMIT viewGone({.client = id, .view = gone.view}); },
                 [&](const StateRequest&) { send(id, encodeObject(state_ ? state_() : QJsonObject())); },
                 [&](const QuitRequest&) { Q_EMIT quitRequested(); },
             },
             message);
  return true;
}

void Server::send(std::uint64_t id, const QByteArray& line) {
  const auto client = clients_.constFind(id);
  if (client == clients_.cend()) return;
  client->socket->write(line);
  client->socket->flush();
}

}  // namespace peek::ipc
