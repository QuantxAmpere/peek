#pragma once

#include <gio/gio.h>
#include <functional>
#include <optional>
#include <string>

#include "GPointers.hpp"

namespace peek_thunar {

// The line to the daemon. Everything is asynchronous, so that Thunar never waits. Lives as long as Thunar.
class Connection {
 public:
  struct Events {
    std::function<void()> connected;  // the daemon knows nothing yet
    std::function<void(const std::string&)> line;
    std::function<void()> broken;  // the daemon has ended
  };

  explicit Connection(Events events);
  Connection(const Connection&) = delete;
  Connection& operator=(const Connection&) = delete;
  Connection(Connection&&) = delete;
  Connection& operator=(Connection&&) = delete;
  ~Connection() = default;

  // Drops the line if there is no connection.
  void send(const std::string& line);
  // Space was pressed: starts the daemon if needed and sends the line once it is there.
  void sendPreview(const std::string& line);

 private:
  void connect();
  void connectLater();
  void onConnected(GSocketConnection* connection);
  void onBroken();
  void readLine();
  void writeMore();
  void startDaemon();

  bool isUrgent() const { return g_get_monotonic_time() < urgentUntil_; }

  Events events_;
  ObjectPointer<GSocketClient> client_;
  ObjectPointer<GSocketConnection> connection_;
  ObjectPointer<GDataInputStream> input_;
  ObjectPointer<GCancellable> cancellable_;  // for everything on the current connection
  std::string outgoing_;
  std::string writing_;
  std::optional<std::string> preview_;  // waits for a connection
  gint64 urgentUntil_ = 0;
  bool connecting_ = false;
  unsigned failures_ = 0;
  guint retryTimer_ = 0;
};

}  // namespace peek_thunar
