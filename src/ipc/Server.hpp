#pragma once

#include <QHash>
#include <QLocalServer>
#include <QLockFile>
#include <QObject>
#include <cstdint>
#include <functional>
#include <memory>

#include "core/Error.hpp"
#include "ipc/Protocol.hpp"

class QLocalSocket;

namespace peek::ipc {

// Views are numbered by each Thunar process on its own, so a view is only unique together with its
// connection.
struct ViewId {
  std::uint64_t client = 0;
  std::uint64_t view = 0;

  bool operator==(const ViewId&) const = default;
};

// The daemon's end of the socket.
class Server : public QObject {
  Q_OBJECT

 public:
  explicit Server(QObject* parent = nullptr);
  ~Server() override;
  Q_DISABLE_COPY_MOVE(Server)

  // Fails if another daemon is running.
  Result<void> listen(const QString& path);

  // Answers `peek --state`.
  void setStateProvider(std::function<QJsonObject()> provider) { state_ = std::move(provider); }

  void sendMove(ViewId view, int dx, int dy);
  void sendEnter(ViewId view, const QByteArray& uri);
  void sendForWindow(QLatin1StringView type, ViewId view);  // see encodeForWindow()

 Q_SIGNALS:
  void selectionChanged(peek::ipc::ViewId view, const QList<QByteArray>& uris, peek::ipc::Place place);
  void previewRequested(std::optional<peek::ipc::ViewId> view, const QList<QByteArray>& uris, peek::ipc::Place place, qint64 timeNs);
  void viewGone(peek::ipc::ViewId view);
  void clientGone(quint64 client);
  void quitRequested();

 private:
  struct Client {
    QLocalSocket* socket = nullptr;
    LineReader reader;
    bool greeted = false;
  };

  void accept();
  void read(std::uint64_t id);
  bool handle(std::uint64_t id, const ToDaemon& message);  // false closes the connection
  void send(std::uint64_t id, const QByteArray& line);

  std::unique_ptr<QLockFile> lock_;
  QLocalServer server_;
  QHash<std::uint64_t, Client> clients_;
  std::uint64_t nextId_ = 1;
  std::function<QJsonObject()> state_;
};

}  // namespace peek::ipc
