#include "app/Daemon.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QMimeDatabase>
#include <QQmlEngine>

#include "core/FileUri.hpp"
#include "core/Paths.hpp"
#include "core/Trace.hpp"
#include "shell/Launcher.hpp"
#include "ui/LucideIconProvider.hpp"
#include "ui/SettingsSingleton.hpp"
#include "viewers/archive/ArchiveDocument.hpp"
#include "viewers/code/CodeDocument.hpp"
#include "viewers/csv/CsvDocument.hpp"
#include "viewers/folder/FolderDocument.hpp"
#include "viewers/font/FontDocument.hpp"
#include "viewers/gcode/GcodeDocument.hpp"
#include "viewers/image/ImageDocument.hpp"
#include "viewers/json/JsonDocument.hpp"
#include "viewers/markdown/MarkdownDocument.hpp"
#include "viewers/media/MediaDocument.hpp"
#include "viewers/mesh/MeshDocument.hpp"
#include "viewers/office/OfficeDocument.hpp"
#include "viewers/office/SheetDocument.hpp"
#include "viewers/other/BinaryDocument.hpp"
#include "viewers/other/OtherDocument.hpp"
#include "viewers/pdf/PdfDocument.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

const QString kMain = u"qrc:/qt/qml/Peek/Ui/Main.qml"_s;

// The one list of viewers. The last one fits everything.
std::vector<ViewerType> viewerTypes() {
  return {ImageDocument::kType,   PdfDocument::kType,  JsonDocument::kType, CsvDocument::kType,   MediaDocument::kType,  MarkdownDocument::kType, CodeDocument::kType,   FolderDocument::kType,
          ArchiveDocument::kType, FontDocument::kType, MeshDocument::kType, GcodeDocument::kType, OfficeDocument::kType, SheetDocument::kType,    BinaryDocument::kType, OtherDocument::kType};
}

// Memory that is only peek's plus its part of what is shared, in bytes.
qint64 memoryInUse() {
  QFile file(u"/proc/self/smaps_rollup"_s);
  if (!file.open(QIODevice::ReadOnly)) return 0;
  for (const QByteArray& line : file.readAll().split('\n')) {
    if (line.startsWith("Pss:")) return line.mid(4).trimmed().split(' ').first().toLongLong() * 1024;
  }
  return 0;
}

// A small file to prepare a viewer with.
FileInfo warmUpFile(const QByteArray& resource) {
  // The program itself is always there; its first bytes bring all the glyphs of a hex dump.
  if (resource.isEmpty()) return probeFile(uriFromPath(QFile::encodeName(QCoreApplication::applicationFilePath())));
  if (resource == ".")  // a folder that is always there
    return probeFile(uriFromPath(QFile::encodeName(QCoreApplication::applicationDirPath())));
  FileInfo info;
  info.uri = "qrc" + resource;
  info.path = resource;
  info.exists = true;
  info.stat.stx_mode = S_IFREG;
  info.mime = QMimeDatabase().mimeTypeForFile(QFile::decodeName(resource));
  return info;
}

constexpr std::chrono::seconds kCleanUpAfter{10};

}  // namespace

Daemon::Daemon()
    : settings_(jobs_, paths::config() + u"/settings.json"_s),
      memory_(jobs_, paths::state() + u"/state.json"_s),
      positions_(jobs_, paths::state() + u"/positions.json"_s),
      cache_(paths::cache()),
      theme_(jobs_),
      motion_(nullptr),
      previewState_(nullptr),
      textSizes_(settings_, memory_),
      fileIcons_(jobs_),
      registry_(viewerTypes()),
      compositor_(Compositor::create()),
      store_(registry_, Context{.jobs = jobs_, .positions = positions_, .settings = settings_, .memory = memory_, .cache = cache_}),
      window_(previewState_, *compositor_, memory_),
      session_(store_,
               Session::Ports{.surface = window_,
                              .probe =
                                  [this](JobPriority priority, const QByteArray& uri, Session::ProbeDone done) {
                                    return jobs_.run(
                                        priority, this, [uri](const std::stop_token&) { return probeFile(uri); },
                                        [this, done = std::move(done)](const FileInfo& info) {
                                          prepareIcons(info);
                                          done(info);
                                        });
                                  },
                              .sendMove = [this](ipc::ViewId view, int dx, int dy) { server_.sendMove(view, dx, dy); }},
               Session::Timing{}),
      warmUp_([this] {
        // The file for the next step has to be there, or nothing of it would be drawn.
        const bool isWaiting = isProbingWarmUp_ || (warmUpDocument_ && !warmUpDocument_->isReady() && !warmUpDocument_->error());
        return !session_.isVisible() && !isWaiting;
      }) {
  Theme::setInstance(&theme_);
  Motion::setInstance(&motion_);
  SettingsSingleton::setInstance(&settings_);
  PreviewState::setInstance(&previewState_);
  TextSizes::setInstance(&textSizes_);
  const auto applySettings = [this] {
    motion_.setEnabled(settings_.animations());
    theme_.setFadeDuration(motion_.normal());
  };
  applySettings();
  connect(&settings_, &Settings::changed, this, applySettings);

  window_.engine()->addImageProvider(u"lucide"_s, new LucideIconProvider);
  window_.setColor(theme_.background());
  connect(&theme_, &Theme::changed, &window_, [this] { window_.setColor(theme_.background()); });

  connectServer();
  connectWindow();
  prepareWarmUp();
}

Daemon::~Daemon() {
  // The viewers let go of their documents before those are deleted.
  window_.present({});
}

Result<void> Daemon::start() {
  if (auto listening = server_.listen(paths::socket()); !listening) return listening;
  window_.load(QUrl(kMain));
  warmUp_.start();
  QTimer::singleShot(kCleanUpAfter, this, [this] {
    cleaningUp_ = jobs_.run(
        JobPriority::kPreload, this,
        [this](const std::stop_token& stop) {
          cache_.cleanUp(stop);
          return true;
        },
        [](bool) {});
  });
  return {};
}

void Daemon::startAlone() {
  window_.load(QUrl(kMain));
}

void Daemon::connectServer() {
  server_.setStateProvider([this] { return state(); });
  connect(&server_, &ipc::Server::selectionChanged, &session_, &Session::selectionChanged);
  connect(&server_, &ipc::Server::previewRequested, this, &Daemon::preview);
  connect(&server_, &ipc::Server::viewGone, &session_, &Session::viewGone);
  connect(&server_, &ipc::Server::clientGone, &session_, &Session::clientGone);
  connect(&server_, &ipc::Server::clientGone, &hider_, &ThunarHider::clientGone);
  connect(compositor_.get(), &Compositor::windowOpened, &hider_, &ThunarHider::windowOpened);
  connect(compositor_.get(), &Compositor::windowClosed, &hider_, &ThunarHider::windowClosed);
  // Not quit(): that asks the window first, which never closes.
  connect(&server_, &ipc::Server::quitRequested, qApp, [] { QCoreApplication::exit(0); }, Qt::QueuedConnection);
}

void Daemon::connectWindow() {
  connect(&window_, &PreviewWindow::actionTriggered, this, &Daemon::act);
  const auto close = [this] {
    if (!session_.isVisible()) return;
    session_.close();
    compositor_->focusOrigin();
  };
  connect(&window_, &PreviewWindow::closeRequested, this, close);
  connect(&previewState_, &PreviewState::sideSwitched, &session_, &Session::switchSide);
  connect(&previewState_, &PreviewState::stepped, &session_, &Session::step);
  connect(&previewState_, &PreviewState::contentChanged, &textSizes_, &TextSizes::nextFile);
  connect(&session_, &Session::saved, &previewState_, &PreviewState::sayNext);
  connect(&previewState_, &PreviewState::linkOpened, this, &Daemon::openLink);
}

void Daemon::prepareWarmUp() {
  warmUp_.add("window", [this] { window_.warmUp(); });
  for (const ViewerType& type : registry_.types()) {
    warmUp_.add(type.name.toByteArray() + " document", [this, &type] {
      isProbingWarmUp_ = true;
      loadingWarmUp_ = jobs_.run(
          JobPriority::kPreload, this, [resource = type.warmUp.toByteArray()](const std::stop_token&) { return warmUpFile(resource); },
          [this, &type](const FileInfo& info) {
            isProbingWarmUp_ = false;
            prepareIcons(info);
            warmUpDocument_ = type.create(info, store_.context());
            warmUpDocument_->load(JobPriority::kPreload);
          });
    });
    warmUp_.add(type.name.toByteArray(), [this, &type] {
      if (!warmUpDocument_) return;
      window_.warmUp(type, warmUpDocument_.get());
      warmUpDocument_.reset();
    });
  }
}

// Draws the icons of a file that is selected, so that they are in the first frame.
void Daemon::prepareIcons(const FileInfo& info) {
  for (const int size : {24, 128}) {
    fileIcons_.find(info.mime.name(), qRound(size * window_.effectiveDevicePixelRatio()));
  }
}

void Daemon::preview(std::optional<ipc::ViewId> view, const QList<QByteArray>& uris, ipc::Place place, qint64 timeNs) {
  trace::eventAt("key", timeNs);
  trace::event("request");
  const bool wasVisible = session_.isVisible();
  if (!wasVisible) compositor_->rememberOrigin();
  session_.preview(view, uris, place);
  if (wasVisible && !session_.isVisible()) compositor_->focusOrigin();
}

void Daemon::act(Action action, bool held) {
  switch (action) {
    case Action::kClose:
      if (!held) Q_EMIT window_.closeRequested();
      return;
    case Action::kOpen:
      if (!held) openFile();
      return;
    case Action::kPreviousColumn:
      session_.move(-1, 0, held);
      return;
    case Action::kNextRow:
      session_.move(0, 1, held);
      return;
    case Action::kPreviousRow:
      session_.move(0, -1, held);
      return;
    case Action::kNextColumn:
      session_.move(1, 0, held);
      return;
    case Action::kSettings:
      previewState_.setSettingsOpen(true);
      return;
    case Action::kSwitchSide:
      if (!held) session_.switchSide();
      return;
    default:
      return;
  }
}

void Daemon::openFile() {
  const Document* document = session_.document();
  if (document == nullptr) return;
  const FileInfo info = document->info();
  const auto origin = session_.origin();
  if (info.isFolder() && origin) {
    server_.sendEnter(*origin, info.uri);
    session_.close();
    compositor_->focusOrigin();
    return;
  }
  launch(info, session_.showsText() ? launcher::OpenAs::kText : launcher::OpenAs::kFile);
}

void Daemon::openLink(const QUrl& url) {
  openingLink_ = jobs_.run(
      JobPriority::kInteractive, this, [url](const std::stop_token&) { return launcher::openLink(url); },
      [this](const Result<void>& opened) {
        if (!opened) Q_EMIT previewState_.message(opened.error().detail);
      });
}

void Daemon::launch(const FileInfo& info, launcher::OpenAs as) {
  launching_ = jobs_.run(
      JobPriority::kInteractive, this, [info, as, terminal = settings_.terminal()](const std::stop_token&) { return launcher::findProgram(info, terminal, as); },
      [this](const Result<launcher::Program>& program) {
        if (!program) {
          Q_EMIT previewState_.message(program.error().detail);
          return;
        }
        // Before the start, so that no window of the program is missed.
        const auto origin = session_.origin();
        const bool hides = settings_.hideThunar() && origin;
        const bool toThunar = settings_.focusAfterOpen() == "thunar"_L1 && !hides;
        session_.close();
        if (hides) hider_.fileOpened(*origin, settings_.bringThunarBack());
        compositor_->focusNextWindow(toThunar ? Compositor::Target::kOrigin : Compositor::Target::kProgram);
        if (const auto started = launcher::start(*program); !started) {
          qWarning("%s", qPrintable(started.error().detail));
        }
      });
}

QJsonObject Daemon::state() const {
  QJsonObject state = session_.state();
  const QJsonObject view = window_.viewState();
  for (auto field = view.begin(); field != view.end(); ++field)
    state.insert(field.key(), field.value());
  state.insert("settingsOpen"_L1, previewState_.settingsOpen());
  state.insert("warm"_L1, warmUp_.isDone());
  state.insert("memory"_L1, memoryInUse());
  return state;
}

}  // namespace peek
