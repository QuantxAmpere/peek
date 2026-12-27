#include "viewers/media/MediaDocument.hpp"

#include <QLocale>
#include <cmath>

#include "core/DiskCache.hpp"
#include "core/Format.hpp"
#include "core/Settings.hpp"
#include "core/Trace.hpp"
#include "viewers/media/WaveformReader.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr int kWaveformVersion = 1;
constexpr QSize kStillSize(1600, 1600);

int matchMedia(const FileInfo& info) {
  if (!info.isLocal() || !info.isRegular()) return 0;
  // Lists of files are text, and notes without instruments make no sound.
  if (info.mime.inherits(u"text/plain"_s) || info.mime.name().contains("midi"_L1)) return 0;
  const auto isMedia = [](const QString& name) {
    return name.startsWith("video/"_L1) || name.startsWith("audio/"_L1) || name == "application/ogg"_L1 ||
           name == "application/x-matroska"_L1 || name == "application/vnd.rn-realmedia"_L1;
  };
  return isMedia(info.mime.name()) ? 10 : 0;
}

}  // namespace

const ViewerType MediaDocument::kType = {
    .name = "media",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Media/MediaView.qml"_s),
    .match = matchMedia,
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<MediaDocument>(info, context);
    },
    .preload = Preload::kAlways,
    .keys = KeyGroup::kMedia,
};

MediaDocument::MediaDocument(const FileInfo& info, const Context& context)
    : Document(info), context_(context), player_(Player::instance(context)) {
  connect(player_, &Player::opened, this, [this] {
    if (!player_->isOpenFor(this)) return;
    setStage(Stage::kReady);
    hideFirst();
  });
  connect(player_, &Player::moved, this, &MediaDocument::follow);
  connect(player_, &Player::failed, this, [this](const QString& reason) {
    if (player_->isOpenFor(this)) fail({.kind = Error::Kind::kBroken, .detail = reason});
  });
  describe();
}

MediaDocument::~MediaDocument() {
  player_->close(this);
}

void MediaDocument::load(JobPriority priority) {
  struct Loaded {
    std::optional<Result<MediaFacts>> facts;
    std::shared_ptr<StillReader> stills;
    QImage first;
  };

  loading_ = context_.jobs.run(
      priority, this,
      [path = info().path](const std::stop_token& stop, Emitter<Loaded>& emit) {
        auto facts = readMediaFacts(path, stop);
        const bool hasPicture = facts && !facts->picture.isEmpty();
        emit({.facts = std::move(facts), .stills = {}, .first = {}});
        Loaded loaded;
        if (!hasPicture || stop.stop_requested()) return loaded;
        if (auto reader = StillReader::open(path, kStillSize)) {
          loaded.stills = *std::move(reader);
          loaded.first = loaded.stills->read(0);
        }
        return loaded;
      },
      [this](Loaded loaded) {
        if (loaded.facts && !*loaded.facts) {
          fail(loaded.facts->error());
        } else if (loaded.facts) {
          take(**std::move(loaded.facts));
        } else if (loaded.stills) {
          stills_ = std::move(loaded.stills);
          first_ = std::move(loaded.first);
          if (isLoading()) showFirst();
        }
      });
}

void MediaDocument::showFirst() {
  if (first_.isNull()) return;
  trace::event("still");
  isFirstShown_ = true;
  Q_EMIT firstChanged();
  if (isLoading()) setStage(Stage::kPartial);
}

void MediaDocument::hideFirst() {
  if (!isFirstShown_) return;
  isFirstShown_ = false;
  Q_EMIT firstChanged();
}

// Shows what is at the place where someone drags to. The player only goes there when the pointer rests.
void MediaDocument::follow() {
  if (!stills_ || !player_->isOpenFor(this) || !player_->isScrubbing()) return;
  if (const auto seconds = wantedStill_.ask(player_->position())) readStill(*seconds);
}

void MediaDocument::readStill(double seconds) {
  looking_ = context_.jobs.run(
      JobPriority::kInteractive, this,
      [reader = stills_, seconds](const std::stop_token&) { return reader->read(seconds); },
      [this](const QImage& still) {
        if (player_->isOpenFor(this) && !still.isNull()) {
          trace::event("still");
          player_->showStill(still);
        }
        if (const auto next = wantedStill_.finish()) readStill(*next);
      });
}

void MediaDocument::take(MediaFacts facts) {
  facts_ = std::move(facts);
  isLoaded_ = true;
  describe();
  Q_EMIT loaded();
  if (facts_.picture.isEmpty()) {
    setStage(Stage::kReady);
    wantWaveform();
  }
  if (isActive_)
    activate();
  else
    player_->open(this, info().path, !facts_.picture.isEmpty(), true);
}

void MediaDocument::activate() {
  isActive_ = true;
  loading_.setPriority(JobPriority::kInteractive);
  listening_.setPriority(JobPriority::kInteractive);
  if (!isLoaded_) return;
  player_->setDuration(facts_.duration);
  player_->open(this, info().path, !facts_.picture.isEmpty(), false);
  if (context_.settings.autoplay()) player_->setPlaying(true);
}

void MediaDocument::deactivate() {
  isActive_ = false;
  player_->close(this);
  if (facts_.picture.isEmpty() || error()) return;
  // The next time starts with the first picture again.
  setStage(Stage::kLoading);
  showFirst();
}

QString MediaDocument::title() const {
  return facts_.title.isEmpty() ? name() : facts_.title;
}

void MediaDocument::wantWaveform() {
  if (!isAudible() || isListening_) return;
  isListening_ = true;
  const QString cached = context_.cache.path(u"waveform"_s, info(), kWaveformVersion);
  listening_ = context_.jobs.run(
      isActive_ ? JobPriority::kInteractive : JobPriority::kPreload, this,
      [path = info().path, cached, &cache = context_.cache](const std::stop_token& stop,
                                                            Emitter<Waveform>& emit) {
        if (const auto data = cache.read(cached)) {
          if (auto waveform = Waveform::load(*data)) return *std::move(waveform);
        }
        auto waveform = readWaveform(path, stop, [&emit](Waveform part) { emit(std::move(part)); });
        if (!waveform) return Waveform();
        DiskCache::write(cached, waveform->save());
        return *std::move(waveform);
      },
      [this](Waveform waveform) {
        if (waveform.pieces.empty()) return;
        if (waveform_.pieces.empty()) trace::event("waveform");
        waveform_ = std::move(waveform);
        Q_EMIT waveformChanged();
      });
}

void MediaDocument::describe() {
  QStringList facts;
  if (!facts_.picture.isEmpty()) {
    facts << u"%1 × %2"_s.arg(facts_.picture.width()).arg(facts_.picture.height());
    // 23.976, 25, 59.94
    if (facts_.picturesPerSecond > 0)
      facts << u"%1 fps"_s.arg(std::round(facts_.picturesPerSecond * 100) / 100);
    facts << facts_.videoCodec;
  } else if (isAudible()) {
    facts << facts_.audioCodec << u"%1 kHz"_s.arg(facts_.sampleRate / 1000.0);
    if (facts_.channels <= 2) facts << (facts_.channels == 1 ? u"mono"_s : u"stereo"_s);
    if (facts_.channels > 2) facts << u"%1 channels"_s.arg(facts_.channels);
  }
  if (facts_.duration > 0) facts << formatTime(facts_.duration);
  facts << formatSize(info().stat.stx_size);
  setFacts(facts.join(u" · "_s));
}

}  // namespace peek
