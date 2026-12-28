#pragma once

#include <QByteArray>
#include <QHash>
#include <QLocalSocket>
#include <QTimer>
#include <functional>

#include "shell/Compositor.hpp"

namespace peek {

// Talks to Hyprland's two sockets: one takes requests, the other tells what happens.
class HyprlandCompositor : public Compositor {
  Q_OBJECT

 public:
  explicit HyprlandCompositor(QString folder, QObject* parent = nullptr);

  std::optional<QSize> currentMonitorSize() const override;
  void rememberOrigin() override;
  void focusOrigin() override;
  void focusNextWindow(Target target) override;

 private:
  void connectEvents();
  void readEvents();
  void handleEvent(QByteArrayView name, const QByteArray& data);
  void askMonitors();
  void askActiveWindow();
  void focus(const QByteArray& address);
  void request(const QByteArray& command, std::function<void(const QByteArray&)> answered);

  QString folder_;
  QLocalSocket events_;
  QTimer reconnectTimer_;

  QHash<QByteArray, QSize> monitors_;  // by name, in logical pixels
  QByteArray currentMonitor_;
  QByteArray activeWindow_;  // addresses without 0x, as in the events
  QByteArray originWindow_;
  QByteArray ownWindow_;  // of peek, while it is open
  bool usesLua_ = true;   // how this Hyprland wants dispatchers written

  std::optional<Target> nextFocus_;
  QTimer nextFocusTimer_;
  QTimer returnTimer_;  // runs while the focus is on its way back to the origin
};

}  // namespace peek
