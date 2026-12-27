#include "Connection.hpp"

#include <gio/gunixsocketaddress.h>
#include <algorithm>
#include <array>
#include <utility>

namespace peek_thunar {
namespace {

constexpr std::array<guint, 4> kRetryAfter = {100, 500, 2'000, 10'000};  // milliseconds
constexpr guint kUrgentRetryAfter = 50;
constexpr gint64 kUrgentFor = 3'000'000;  // microseconds
constexpr std::size_t kMaxOutgoing = 4'000'000;

ObjectPointer<GSocketAddress> daemonAddress() {
  const CharPointer path(g_build_filename(g_get_user_runtime_dir(), "peek", "socket", nullptr));
  return ObjectPointer<GSocketAddress>(g_unix_socket_address_new(path.get()));
}

bool spawn(std::initializer_list<const char*> command) {
  std::array<char*, 5> arguments{};
  std::ranges::transform(command, arguments.begin(), [](const char* word) { return g_strdup(word); });
  constexpr auto kFlags =
      static_cast<GSpawnFlags>(G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL);
  const bool started =
      g_spawn_async(nullptr, arguments.data(), nullptr, kFlags, nullptr, nullptr, nullptr, nullptr) != FALSE;
  for (char* word : arguments)
    g_free(word);
  return started;
}

}  // namespace

Connection::Connection(Events events) : events_(std::move(events)), client_(g_socket_client_new()) {
  connect();
}

void Connection::send(const std::string& line) {
  if (connection_ == nullptr || outgoing_.size() > kMaxOutgoing) return;
  outgoing_ += line;
  writeMore();
}

void Connection::sendPreview(const std::string& line) {
  if (connection_ != nullptr) {
    send(line);
    return;
  }
  preview_ = line;
  const bool isStarting = isUrgent();
  urgentUntil_ = g_get_monotonic_time() + kUrgentFor;
  if (!isStarting) startDaemon();
  connect();
}

void Connection::connect() {
  if (connection_ != nullptr || connecting_) return;
  if (retryTimer_ != 0) g_source_remove(std::exchange(retryTimer_, 0));
  connecting_ = true;
  const ObjectPointer<GSocketAddress> address = daemonAddress();
  const auto done = [](GObject* source, GAsyncResult* result, gpointer self) {
    GError* error = nullptr;
    GSocketConnection* connection = g_socket_client_connect_finish(G_SOCKET_CLIENT(source), result, &error);
    const ErrorPointer owner(error);
    static_cast<Connection*>(self)->onConnected(connection);
  };
  g_socket_client_connect_async(client_.get(), G_SOCKET_CONNECTABLE(address.get()), nullptr, done, this);
}

void Connection::connectLater() {
  if (retryTimer_ != 0) return;
  if (!isUrgent()) preview_.reset();
  const guint delay = isUrgent() ? kUrgentRetryAfter
                                 : kRetryAfter.at(std::min<std::size_t>(failures_, kRetryAfter.size() - 1));
  ++failures_;
  const auto retry = [](gpointer self) -> gboolean {
    static_cast<Connection*>(self)->retryTimer_ = 0;
    static_cast<Connection*>(self)->connect();
    return G_SOURCE_REMOVE;
  };
  retryTimer_ = g_timeout_add(delay, retry, this);
}

void Connection::onConnected(GSocketConnection* connection) {
  connecting_ = false;
  if (connection == nullptr) {
    connectLater();
    return;
  }
  connection_.reset(connection);
  cancellable_.reset(g_cancellable_new());
  input_.reset(g_data_input_stream_new(g_io_stream_get_input_stream(G_IO_STREAM(connection))));
  failures_ = 0;
  urgentUntil_ = 0;
  outgoing_.clear();
  send("{\"type\":\"hello\",\"role\":\"thunar\",\"version\":1}\n");
  events_.connected();
  if (preview_) send(*preview_);
  preview_.reset();
  readLine();
}

void Connection::onBroken() {
  g_cancellable_cancel(cancellable_.get());
  input_.reset();
  connection_.reset();
  outgoing_.clear();
  events_.broken();
  connectLater();
}

void Connection::readLine() {
  const auto done = [](GObject* source, GAsyncResult* result, gpointer self) {
    GError* error = nullptr;
    const CharPointer line(
        g_data_input_stream_read_line_finish(G_DATA_INPUT_STREAM(source), result, nullptr, &error));
    const ErrorPointer owner(error);
    // Belongs to a connection that has been given up already.
    if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED) != FALSE) return;
    auto* connection = static_cast<Connection*>(self);
    if (line == nullptr) {
      connection->onBroken();
      return;
    }
    connection->events_.line(line.get());
    if (connection->connection_ != nullptr) connection->readLine();
  };
  g_data_input_stream_read_line_async(input_.get(), G_PRIORITY_DEFAULT, cancellable_.get(), done, this);
}

void Connection::writeMore() {
  if (!writing_.empty() || outgoing_.empty() || connection_ == nullptr) return;
  writing_ = std::exchange(outgoing_, {});
  const auto done = [](GObject* source, GAsyncResult* result, gpointer self) {
    GError* error = nullptr;
    const bool written =
        g_output_stream_write_all_finish(G_OUTPUT_STREAM(source), result, nullptr, &error) != FALSE;
    const ErrorPointer owner(error);
    auto* connection = static_cast<Connection*>(self);
    connection->writing_.clear();
    // The reading side notices a broken connection too, and does the rest.
    if (written || connection->connection_ != nullptr) connection->writeMore();
  };
  g_output_stream_write_all_async(g_io_stream_get_output_stream(G_IO_STREAM(connection_.get())),
                                  writing_.data(), writing_.size(), G_PRIORITY_DEFAULT, cancellable_.get(),
                                  done, this);
}

void Connection::startDaemon() {
  GError* error = nullptr;
  const ObjectPointer<GSubprocess> systemctl(
      g_subprocess_new(static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDERR_SILENCE), &error, "systemctl",
                       "--user", "start", "peek.service", nullptr));
  const ErrorPointer owner(error);
  if (systemctl == nullptr) {
    spawn({"peek", "--daemon"});
    return;
  }
  const auto done = [](GObject* source, GAsyncResult* result, gpointer) {
    const bool started = g_subprocess_wait_check_finish(G_SUBPROCESS(source), result, nullptr) != FALSE;
    if (!started) spawn({"peek", "--daemon"});  // there is no such service
  };
  g_subprocess_wait_check_async(systemctl.get(), nullptr, done, nullptr);
}

}  // namespace peek_thunar
