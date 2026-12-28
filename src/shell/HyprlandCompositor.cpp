#include "shell/HyprlandCompositor.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <chrono>
#include <cmath>
#include <utility>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;
using std::chrono_literals::operator""s;

constexpr auto kReconnectAfter = 2s;
constexpr auto kUrgentWithin = 3s;
constexpr auto kNewWindowWithin = 10s;
constexpr auto kOwnClass = "peek";

QSize logicalSize(const QJsonObject& monitor) {
  const double scale = monitor.value("scale"_L1).toDouble(1);
  QSize size(monitor.value("width"_L1).toInt(), monitor.value("height"_L1).toInt());
  if (monitor.value("transform"_L1).toInt() % 2 == 1) size.transpose();
  return {static_cast<int>(std::lround(size.width() / scale)), static_cast<int>(std::lround(size.height() / scale))};
}

// Hyprland moves the mouse into the middle of a window that gets the focus this way, unless `no_warps` is set. It
// is, just for this one, and Hyprland does nothing else in the meantime. Moving the mouse back afterwards would
// not do: with `follow_mouse` the window under it would take the focus.
QByteArray focusWithoutMouse(const QByteArray& address) {
  return "eval local warps = hl.get_config(\"cursor.no_warps\"); hl.config({ cursor = { no_warps = true } }); "
         "pcall(function() hl.dispatch(hl.dsp.focus({ window = \"address:0x" +
         address + "\" })) end); hl.config({ cursor = { no_warps = warps } })";
}

}  // namespace

HyprlandCompositor::HyprlandCompositor(QString folder, QObject* parent) : Compositor(parent), folder_(std::move(folder)) {
  reconnectTimer_.setSingleShot(true);
  reconnectTimer_.setInterval(kReconnectAfter);
  connect(&reconnectTimer_, &QTimer::timeout, this, &HyprlandCompositor::connectEvents);
  nextFocusTimer_.setSingleShot(true);
  connect(&nextFocusTimer_, &QTimer::timeout, this, [this] { nextFocus_.reset(); });

  connect(&events_, &QLocalSocket::readyRead, this, &HyprlandCompositor::readEvents);
  connect(&events_, &QLocalSocket::connected, this, [this] {
    askMonitors();
    askActiveWindow();
  });
  connect(&events_, &QLocalSocket::disconnected, this, [this] { reconnectTimer_.start(); });
  connect(&events_, &QLocalSocket::errorOccurred, this, [this] { reconnectTimer_.start(); });
  connectEvents();
}

std::optional<QSize> HyprlandCompositor::currentMonitorSize() const {
  const auto monitor = monitors_.constFind(currentMonitor_);
  if (monitor == monitors_.cend()) return std::nullopt;
  return *monitor;
}

void HyprlandCompositor::rememberOrigin() {
  originWindow_ = activeWindow_;
}

void HyprlandCompositor::focusOrigin() {
  focus(originWindow_);
}

void HyprlandCompositor::focusNextWindow(Target target) {
  nextFocus_ = target;
  nextFocusTimer_.start(target == Target::kProgram ? kUrgentWithin : kNewWindowWithin);
  if (target == Target::kOrigin) focusOrigin();
}

void HyprlandCompositor::connectEvents() {
  events_.connectToServer(folder_ + u"/.socket2.sock"_s);
}

void HyprlandCompositor::readEvents() {
  while (events_.canReadLine()) {
    const QByteArray line = events_.readLine().trimmed();
    const qsizetype separator = line.indexOf(">>");
    if (separator < 0) continue;
    handleEvent(QByteArrayView(line).first(separator), line.mid(separator + 2));
  }
}

void HyprlandCompositor::handleEvent(QByteArrayView name, const QByteArray& data) {
  if (name == "activewindowv2") {
    activeWindow_ = data;
  } else if (name == "focusedmonv2" || name == "focusedmon") {
    currentMonitor_ = data.left(data.indexOf(','));
    if (!monitors_.contains(currentMonitor_)) askMonitors();
  } else if (name.startsWith("monitoradded") || name.startsWith("monitorremoved") || name == "configreloaded") {
    askMonitors();
  } else if (name == "openwindow") {
    // address,workspace,class,title
    const QList<QByteArray> fields = data.split(',');
    if (fields.size() < 3 || fields.at(2) == kOwnClass) return;
    Q_EMIT windowOpened(fields.at(0), fields.at(2));
    if (!nextFocus_) return;
    // A new window gets the focus by itself. That is right for the program and has to be undone for the
    // origin.
    if (std::exchange(nextFocus_, std::nullopt) == Target::kOrigin) focusOrigin();
  } else if (name == "urgent") {
    if (nextFocus_ != Target::kProgram) return;
    nextFocus_.reset();
    focus(data);
    Q_EMIT windowOpened(data, {});
  } else if (name == "closewindow") {
    Q_EMIT windowClosed(data);
  }
}

void HyprlandCompositor::askMonitors() {
  request("j/monitors", [this](const QByteArray& answer) {
    const QJsonArray monitors = QJsonDocument::fromJson(answer).array();
    if (monitors.isEmpty()) return;
    monitors_.clear();
    for (const QJsonValue value : monitors) {
      const QJsonObject monitor = value.toObject();
      const QByteArray name = monitor.value("name"_L1).toString().toUtf8();
      monitors_.insert(name, logicalSize(monitor));
      if (monitor.value("focused"_L1).toBool()) currentMonitor_ = name;
    }
  });
}

void HyprlandCompositor::askActiveWindow() {
  request("j/activewindow", [this](const QByteArray& answer) {
    const QString address = QJsonDocument::fromJson(answer).object().value("address"_L1).toString();
    if (activeWindow_.isEmpty()) activeWindow_ = address.toUtf8().replace("0x", "");
  });
}

void HyprlandCompositor::focus(const QByteArray& address) {
  if (address.isEmpty()) return;
  const QByteArray classic = "dispatch focuswindow address:0x" + address;
  request(usesLua_ ? focusWithoutMouse(address) : classic, [this, classic](const QByteArray& answer) {
    // An error comes from Lua itself, for example because the window is gone.
    if (answer.trimmed() == "ok" || answer.startsWith("error") || !usesLua_) return;
    usesLua_ = false;  // the configuration is not in Lua
    request(classic, [](const QByteArray&) {});
  });
}

// One connection per request; Hyprland closes it after the answer.
void HyprlandCompositor::request(const QByteArray& command, std::function<void(const QByteArray&)> answered) {
  auto* socket = new QLocalSocket(this);
  connect(socket, &QLocalSocket::connected, socket, [socket, command] {
    socket->write(command);
    // Hyprland stands still until it has read the request. If that waited for the event loop, and this thread
    // first waited for Hyprland, for example to create a window, the whole desktop would freeze for seconds.
    socket->flush();
  });
  connect(socket, &QLocalSocket::disconnected, socket, [socket, answered = std::move(answered)] {
    answered(socket->readAll());
    socket->deleteLater();
  });
  connect(socket, &QLocalSocket::errorOccurred, socket, [socket] {
    if (socket->state() != QLocalSocket::ConnectedState) socket->deleteLater();
  });
  socket->connectToServer(folder_ + u"/.socket.sock"_s);
}

}  // namespace peek
