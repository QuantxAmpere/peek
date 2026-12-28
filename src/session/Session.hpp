#pragma once

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>

#include "ipc/Server.hpp"
#include "session/DocumentStore.hpp"

namespace peek {

// The window, as the session sees it.
class PreviewSurface {
 public:
  struct Content {
    Document* document = nullptr;  // null while nothing is known yet
    const ViewerType* viewer = nullptr;
    QString name;
    ipc::Place place;         // among the selected files, or those of the folder
    bool canMove = false;     // whether there may be other files to go to
    Side side = Side::kNone;  // what is seen of the file, if there is another side
    bool fade = true;
  };

  PreviewSurface() = default;
  Q_DISABLE_COPY_MOVE(PreviewSurface)
  virtual ~PreviewSurface() = default;

  // Replaces what is shown. Afterwards the previous document is not used any more.
  virtual void present(const Content& content) = 0;
  virtual void open() = 0;
  virtual void close() = 0;
};

// Decides what is shown. Knows the window, Thunar and the disk only through interfaces.
class Session : public QObject {
  Q_OBJECT

 public:
  using ProbeDone = std::function<void(const FileInfo&)>;

  struct Ports {
    PreviewSurface& surface;
    std::function<Job(JobPriority, const QByteArray& uri, ProbeDone)> probe;
    std::function<void(ipc::ViewId, int dx, int dy)> sendMove;
  };

  struct Timing {
    std::chrono::milliseconds waitForProbe{20};     // before the window opens without knowing the file
    std::chrono::milliseconds settle{30};           // a file is only loaded once the selection has stayed on it
    std::chrono::milliseconds pause{150};           // unless there was no change for this long
    std::chrono::milliseconds keepOld{60};          // how long the old file stays while the next one loads
    std::chrono::milliseconds keepSaved{3'000};     // the same after saving, because both look the same
    std::chrono::milliseconds moveAnswer{50};       // how long to wait for the selection that follows a move
    std::chrono::milliseconds preloadPause{150};    // for Preload::kAfterPause
    std::chrono::milliseconds forgetAfter{30'000};  // closed for this long: free the memory
  };

  Session(DocumentStore& store, Ports ports, Timing timing, QObject* parent = nullptr);

  // From Thunar and the command line
  void selectionChanged(ipc::ViewId view, const QList<QByteArray>& uris, ipc::Place place = {});
  void preview(std::optional<ipc::ViewId> view, const QList<QByteArray>& uris, ipc::Place place = {});
  void viewGone(ipc::ViewId view);
  void clientGone(quint64 client);

  // From the window
  void move(int dx, int dy, bool held);
  void step(int direction);  // to the next file in their order, or with -1 to the one before
  void switchSide();         // from the text of the file to its bytes, or back
  void close();

  bool isVisible() const { return visible_; }

  std::optional<ipc::ViewId> origin() const { return origin_; }

  // The document of the file, even if it could not be opened and something else explains that. Null if there
  // is none.
  const Document* document() const { return shown_; }

  // Whether the preview shows the text of the file, and not its bytes or a picture of what is in it.
  bool showsText() const;

  QJsonObject state() const;

 Q_SIGNALS:
  void opened();
  void closed();
  void saved(const QString& text);  // the file is about to be shown again, as it is now
  void forgotten();                 // the memory of the last files has been given back

 private:
  void openFile(const QByteArray& uri);
  void probed(const FileInfo& info);
  void show(const DocumentStore::Entry& entry);
  void present();
  void presentUnknown();
  void showWindow();
  void documentStageChanged(const Document* document);
  void documentSaved(const QByteArray& uri, const QString& text);
  void preload(const QByteArray& uri);
  void cancelPreload();
  void goTo(qsizetype index, bool held);
  ipc::Place place() const;
  void sendMove(int dx, int dy);
  void moveAnswered();
  void forget();
  const ViewerType* otherSide(const Document* document, const ViewerType* viewer) const;
  PreviewSurface::Content content(Document* document, const ViewerType* viewer) const;

  DocumentStore& store_;
  Ports ports_;
  Timing timing_;

  bool visible_ = false;
  std::optional<ipc::ViewId> origin_;
  QList<QByteArray> files_;
  qsizetype index_ = 0;
  ipc::Place inFolder_;  // of a single file
  QByteArray wanted_;    // the file that is shown or on its way
  bool fade_ = true;
  bool isShownAgain_ = false;  // the file on its way is what is shown already, after saving it

  Job probe_;
  const DocumentStore::Entry* incoming_ = nullptr;  // loading, while the previous file is still visible
  Document* shown_ = nullptr;
  const ViewerType* shownType_ = nullptr;
  std::unique_ptr<Document> explanation_;  // stands in for `shown_` if that could not be opened
  QMetaObject::Connection stageConnection_;
  QMetaObject::Connection savedConnection_;

  Job preloadProbe_;
  std::optional<FileInfo> preloadLater_;

  struct Move {
    int dx = 0;
    int dy = 0;
  };

  bool moveOnItsWay_ = false;
  std::optional<Move> nextMove_;

  QElapsedTimer sinceChange_;
  QTimer openTimer_;
  QTimer settleTimer_;
  QTimer switchTimer_;
  QTimer moveTimer_;
  QTimer preloadTimer_;
  QTimer forgetTimer_;
};

}  // namespace peek
