#include "session/Session.hpp"

#include <malloc.h>
#include <algorithm>

#include "core/FileUri.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;

QLatin1StringView stageName(Document::Stage stage) {
  switch (stage) {
    case Document::Stage::kLoading:
      return "loading"_L1;
    case Document::Stage::kPartial:
      return "partial"_L1;
    case Document::Stage::kReady:
      return "ready"_L1;
    case Document::Stage::kFailed:
      return "failed"_L1;
  }
  return {};
}

}  // namespace

Session::Session(DocumentStore& store, Ports ports, Timing timing, QObject* parent) : QObject(parent), store_(store), ports_(std::move(ports)), timing_(timing) {
  const auto setUp = [this](QTimer& timer, std::chrono::milliseconds interval, auto action) {
    timer.setSingleShot(true);
    timer.setTimerType(Qt::PreciseTimer);
    timer.setInterval(interval);
    connect(&timer, &QTimer::timeout, this, action);
  };
  setUp(openTimer_, timing_.waitForProbe, &Session::presentUnknown);
  setUp(settleTimer_, timing_.settle, [this] { openFile(wanted_); });
  setUp(switchTimer_, timing_.keepOld, &Session::present);
  setUp(moveTimer_, timing_.moveAnswer, &Session::moveAnswered);
  setUp(preloadTimer_, timing_.preloadPause, [this] {
    if (preloadLater_) store_.preload(*preloadLater_);
    preloadLater_.reset();
  });
  setUp(forgetTimer_, timing_.forgetAfter, &Session::forget);
}

void Session::selectionChanged(ipc::ViewId view, const QList<QByteArray>& uris, ipc::Place place) {
  if (!visible_) {
    if (uris.isEmpty()) {
      cancelPreload();
    } else {
      preload(uris.first());
    }
    return;
  }
  if (origin_ != view) return;
  if (uris.size() == 1) {
    files_ = uris;
    index_ = 0;
    inFolder_ = place;
    const bool isNew = uris.first() != wanted_;
    if (isNew) {
      wanted_ = uris.first();
      const bool afterPause = !sinceChange_.isValid() || sinceChange_.durationElapsed() >= timing_.pause;
      sinceChange_.start();
      // Whatever was loading is not wanted any more.
      probe_.cancel();
      incoming_ = nullptr;
      switchTimer_.stop();
      if (afterPause && !settleTimer_.isActive()) {
        openFile(wanted_);
      } else {
        settleTimer_.start();
      }
    }
  }
  if (!uris.isEmpty()) moveAnswered();
}

void Session::preview(std::optional<ipc::ViewId> view, const QList<QByteArray>& uris, ipc::Place place) {
  if (uris.isEmpty()) return;
  if (visible_ && uris.contains(wanted_) && (uris.size() == 1 || uris == files_)) {
    close();
    return;
  }
  origin_ = view;
  files_ = uris;
  index_ = 0;
  inFolder_ = place;
  fade_ = visible_;
  settleTimer_.stop();
  forgetTimer_.stop();
  preloadProbe_.cancel();
  preloadTimer_.stop();
  preloadLater_.reset();
  if (!visible_) openTimer_.start();
  openFile(uris.first());
}

void Session::viewGone(ipc::ViewId view) {
  if (origin_ == view) {
    origin_.reset();
    nextMove_.reset();
  }
  if (!visible_) cancelPreload();
}

void Session::clientGone(quint64 client) {
  if (origin_ && origin_->client == client) viewGone(*origin_);
}

void Session::move(int dx, int dy, bool held) {
  if (!visible_) return;
  fade_ = !held;
  if (files_.size() <= 1) {
    if (origin_) sendMove({.dx = dx, .dy = dy, .wrap = !held});
    return;
  }
  goTo(index_ + dx + dy, held);
}

void Session::step(int direction) {
  if (!visible_) return;
  fade_ = true;
  if (files_.size() > 1) {
    goTo(index_ + direction, false);
  } else if (origin_) {
    // Both together: along the order of the files, whether the view fills rows or columns with them.
    sendMove({.dx = direction, .dy = direction, .wrap = true});
  }
}

// One of several selected files.
void Session::goTo(qsizetype index, bool held) {
  // A key that is held stops at the ends, otherwise nobody could go there with it.
  const qsizetype last = files_.size() - 1;
  qsizetype next = std::clamp<qsizetype>(index, 0, last);
  if (next != index && !held) next = index < 0 ? last : 0;
  if (next == index_) return;
  index_ = next;
  wanted_ = files_.at(index_);
  if (held) {
    settleTimer_.start();
  } else {
    openFile(wanted_);
  }
}

void Session::switchSide() {
  if (!visible_ || shown_ == nullptr || incoming_ != nullptr) return;
  const ViewerType* other = otherSide(shown_, explanation_ ? &store_.registry().fallback() : shownType_);
  if (other == nullptr) return;
  fade_ = true;
  show(store_.open(shown_->info(), other));
}

void Session::close() {
  if (!visible_ && !openTimer_.isActive()) return;
  for (QTimer* timer : {&openTimer_, &settleTimer_, &switchTimer_, &moveTimer_})
    timer->stop();
  probe_.cancel();
  incoming_ = nullptr;
  moveOnItsWay_ = false;
  nextMove_.reset();
  wanted_.clear();
  visible_ = false;
  ports_.surface.close();
  if (shown_ != nullptr) shown_->deactivate();
  forgetTimer_.start();
  Q_EMIT closed();
}

bool Session::showsText() const {
  return visible_ && shown_ != nullptr && !explanation_ && shownType_->side == Side::kText;
}

QJsonObject Session::state() const {
  QJsonObject state{{"visible"_L1, visible_}, {"uri"_L1, QJsonValue()}, {"viewer"_L1, QJsonValue()}, {"stage"_L1, QJsonValue()}, {"error"_L1, QJsonValue()}, {"index"_L1, index_}, {"count"_L1, files_.size()}};
  if (!visible_ || shown_ == nullptr) return state;
  state["place"_L1] = QJsonObject{{"index"_L1, place().index}, {"count"_L1, place().count}};
  state["uri"_L1] = QString::fromUtf8(shown_->info().uri);
  state["viewer"_L1] = QString::fromLatin1(shownType_->name);
  state["stage"_L1] = stageName(shown_->stage());
  state["unsaved"_L1] = shown_->isUnsaved();
  if (shown_->error()) state["error"_L1] = shown_->errorText();
  return state;
}

void Session::openFile(const QByteArray& uri) {
  if (wanted_ != uri) isShownAgain_ = false;
  wanted_ = uri;
  settleTimer_.stop();
  switchTimer_.stop();
  incoming_ = nullptr;
  probe_ = ports_.probe(JobPriority::kInteractive, uri, [this](const FileInfo& info) { probed(info); });
}

void Session::probed(const FileInfo& info) {
  show(store_.open(info));
}

void Session::show(const DocumentStore::Entry& entry) {
  Document* document = entry.document.get();
  if (document == shown_ && visible_) return;  // back at the file that is still there
  incoming_ = &entry;
  // From here on: the stages of the new file count, not those of the old one.
  disconnect(stageConnection_);
  stageConnection_ = connect(document, &Document::stageChanged, this, [this, document] { documentStageChanged(document); });
  if (!visible_ || shown_ == nullptr || document->stage() != Document::Stage::kLoading) {
    present();
  } else {
    switchTimer_.start(isShownAgain_ ? timing_.keepSaved : timing_.keepOld);
  }
}

void Session::present() {
  if (incoming_ == nullptr) return;
  switchTimer_.stop();
  isShownAgain_ = false;
  Document* document = incoming_->document.get();
  shownType_ = incoming_->type;
  incoming_ = nullptr;
  Document* previous = std::exchange(shown_, document);
  disconnect(savedConnection_);
  savedConnection_ = connect(document, &Document::saved, this, &Session::documentSaved);

  std::unique_ptr<Document> explanation;
  if (document->stage() == Document::Stage::kFailed) {
    explanation = store_.registry().fallback().create(document->info(), store_.context());
    explanation->load(JobPriority::kInteractive);
    explanation->activate();
    explanation->explain(document->error().value_or(Error{}));
  }
  ports_.surface.present(explanation ? content(explanation.get(), &store_.registry().fallback()) : content(document, shownType_));
  explanation_ = std::move(explanation);
  if (visible_ && previous != nullptr && previous != document) previous->deactivate();
  store_.show(document);
  showWindow();
}

// The disk is slow. Opens the window with nothing but the name.
void Session::presentUnknown() {
  shown_ = nullptr;
  shownType_ = nullptr;
  ports_.surface.present(content(nullptr, nullptr));
  explanation_.reset();
  store_.show(nullptr);
  showWindow();
}

void Session::showWindow() {
  openTimer_.stop();
  if (visible_) return;
  visible_ = true;
  sinceChange_.invalidate();
  ports_.surface.open();
  Q_EMIT opened();
}

void Session::documentStageChanged(const Document* document) {
  if (incoming_ != nullptr && incoming_->document.get() == document) {
    if (isShownAgain_ && document->stage() == Document::Stage::kPartial) return;
    present();
  } else if (shown_ == document && document->stage() == Document::Stage::kFailed) {
    const DocumentStore::Entry& entry = store_.open(document->info(), shownType_);
    if (entry.document.get() != document) return;
    incoming_ = &entry;
    if (visible_) present();
  }
}

void Session::documentSaved(const QByteArray& uri, const QString& text) {
  if (!visible_ || incoming_ != nullptr || shown_ == nullptr || wanted_ != shown_->info().uri) return;
  Q_EMIT saved(text);
  if (files_.size() == 1) files_ = {uri};
  fade_ = false;
  openFile(uri);
  isShownAgain_ = true;
}

void Session::preload(const QByteArray& uri) {
  preloadTimer_.stop();
  preloadLater_.reset();
  preloadProbe_ = ports_.probe(JobPriority::kPreload, uri, [this](const FileInfo& info) {
    if (visible_) return;
    const Preload rule = info.isLocal() ? store_.registry().find(info).preload : Preload::kNever;
    if (rule == Preload::kAlways) {
      store_.preload(info);
      return;
    }
    store_.cancelPreload();
    if (rule == Preload::kNever) return;
    preloadLater_ = info;
    preloadTimer_.start();
  });
}

void Session::cancelPreload() {
  preloadProbe_.cancel();
  preloadTimer_.stop();
  preloadLater_.reset();
  store_.cancelPreload();
}

// Holding a key must not pile up work: one move is on its way at most, and only the newest one waits.
void Session::sendMove(ipc::Move move) {
  if (moveOnItsWay_) {
    nextMove_ = move;
    return;
  }
  if (!origin_) return;
  moveOnItsWay_ = true;
  moveTimer_.start();
  ports_.sendMove(*origin_, move);
}

void Session::moveAnswered() {
  moveTimer_.stop();
  moveOnItsWay_ = false;
  if (!nextMove_) return;
  const ipc::Move move = *nextMove_;
  nextMove_.reset();
  sendMove(move);
}

void Session::forget() {
  if (visible_) return;
  disconnect(stageConnection_);
  ports_.surface.present({});
  shown_ = nullptr;
  explanation_.reset();
  store_.show(nullptr);
  store_.clear();
  malloc_trim(0);
  Q_EMIT forgotten();
}

const ViewerType* Session::otherSide(const Document* document, const ViewerType* viewer) const {
  if (document == nullptr || viewer == nullptr) return nullptr;
  return store_.registry().otherSide(document->info(), *viewer, viewer != shownType_);
}

ipc::Place Session::place() const {
  return files_.size() > 1 ? ipc::Place{.index = index_, .count = files_.size()} : inFolder_;
}

PreviewSurface::Content Session::content(Document* document, const ViewerType* viewer) const {
  return {.document = document,
          .viewer = viewer,
          .name = displayName(wanted_),
          .place = place(),
          .canMove = files_.size() > 1 || origin_.has_value(),
          .side = otherSide(document, viewer) == nullptr ? Side::kNone : viewer->side,
          .fade = fade_ && visible_};
}

}  // namespace peek
