#pragma once

#include <QObject>
#include <memory>

#include "core/DiskCache.hpp"
#include "core/JobPool.hpp"
#include "core/JsonFile.hpp"
#include "core/Positions.hpp"
#include "core/Settings.hpp"
#include "ipc/Server.hpp"
#include "session/DocumentStore.hpp"
#include "session/Session.hpp"
#include "session/WarmUp.hpp"
#include "shell/Compositor.hpp"
#include "shell/Launcher.hpp"
#include "shell/PreviewState.hpp"
#include "shell/PreviewWindow.hpp"
#include "shell/ThunarHider.hpp"
#include "theme/Motion.hpp"
#include "theme/Theme.hpp"
#include "ui/FileIcons.hpp"
#include "ui/TextSizes.hpp"

namespace peek {

// Puts all parts together and connects them.
class Daemon : public QObject {
  Q_OBJECT

 public:
  Daemon();
  ~Daemon() override;
  Q_DISABLE_COPY_MOVE(Daemon)

  Result<void> start();
  // Without a socket, next to a daemon that runs already.
  void startAlone();

  PreviewWindow& window() { return window_; }

  // Shows files: what the socket asks for.
  void preview(std::optional<ipc::ViewId> view, const QList<QByteArray>& uris, ipc::Place place, qint64 timeNs);
  // What `peek --state` prints.
  QJsonObject state() const;

 private:
  void connectServer();
  void connectWindow();
  void prepareWarmUp();
  void prepareIcons(const FileInfo& info);
  void act(Action action, bool held);
  void openFile();
  void openLink(const QUrl& url);
  void launch(const FileInfo& info, launcher::OpenAs as);

  JobPool jobs_;
  Settings settings_;
  JsonFile memory_;  // state.json: what peek remembers without being asked
  Positions positions_;
  DiskCache cache_;
  Theme theme_;
  Motion motion_;
  PreviewState previewState_;
  TextSizes textSizes_;
  FileIcons fileIcons_;
  ViewerRegistry registry_;
  std::unique_ptr<Compositor> compositor_;
  DocumentStore store_;
  PreviewWindow window_;
  Session session_;
  ipc::Server server_;
  ThunarHider hider_{{.close = [this](ipc::ViewId view) { server_.sendForWindow(QLatin1StringView("close"), view); },
                      .hide = [this](ipc::ViewId view) { server_.sendForWindow(QLatin1StringView("hide"), view); },
                      .show = [this](ipc::ViewId view) { server_.sendForWindow(QLatin1StringView("show"), view); }}};
  WarmUp warmUp_;
  Job launching_;
  Job openingLink_;
  Job loadingWarmUp_;
  Job cleaningUp_;
  bool isProbingWarmUp_ = false;
  std::unique_ptr<Document> warmUpDocument_;
};

}  // namespace peek
