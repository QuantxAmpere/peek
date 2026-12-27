#pragma once

#include <QByteArray>
#include <QObject>
#include <QTimer>
#include <chrono>
#include <functional>
#include <optional>
#include <vector>

#include "ipc/Server.hpp"

namespace peek {

// Makes a window of Thunar go away once the window of the program is there that opens a file from it, and
// brings it back when that one is closed.
class ThunarHider : public QObject {
  Q_OBJECT

 public:
  struct Ports {
    std::function<void(ipc::ViewId)> close;  // for good
    std::function<void(ipc::ViewId)> hide;
    std::function<void(ipc::ViewId)> show;
  };

  // `patience`: how long after opening a file a new window is taken for the one of its program.
  explicit ThunarHider(Ports ports, std::chrono::milliseconds patience = std::chrono::seconds(10),
                       QObject* parent = nullptr);

  // A file from this view is being opened.
  void fileOpened(ipc::ViewId view, bool comesBack);

  // What happens to the windows of all other programs, by their address.
  void windowOpened(const QByteArray& window, const QByteArray& program);
  void windowClosed(const QByteArray& window);

  // Thunar has ended or closed the window itself.
  void viewGone(ipc::ViewId view);
  void clientGone(quint64 client);

 private:
  struct Opening {
    ipc::ViewId view;
    bool comesBack = false;
  };

  struct Hidden {
    ipc::ViewId view;
    QByteArray window;  // of the program
    QByteArray later;   // the newest one that was opened shortly after it
  };

  Ports ports_;
  std::optional<Opening> opening_;   // waits for its window
  std::optional<ipc::ViewId> last_;  // of the last program, as long as it may open more windows
  QTimer patience_;
  std::vector<Hidden> hidden_;
};

}  // namespace peek
