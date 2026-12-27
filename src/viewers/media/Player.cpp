#include "viewers/media/Player.hpp"

#include <mpv/client.h>

#include <QCoreApplication>
#include <algorithm>
#include <cmath>
#include <vector>

#include "core/Trace.hpp"
#include "viewers/media/Mpv.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;
using std::chrono_literals::operator""ms;

constexpr auto kRest = 60ms;
constexpr auto kLetGo = 200ms;
constexpr auto kGiveUp = 1000ms;
// Starting to decode on the graphics card stops everything else that draws for up to 200 ms. So the window
// comes first, and a file that is only selected has to stay so for a while.
constexpr auto kStart = 60ms;
constexpr auto kStartUnseen = 1000ms;
constexpr auto kRelease = 25000ms;      // a little before DocumentStore gives free memory back to the system
constexpr double kLongestGuess = 0.25;  // how far the position is worked out without news from mpv
constexpr double kPictureLength = 0.2;  // at most, for all but slide shows
constexpr double kLastPicture = 0.05;   // an exact place at the very end would have no picture

}  // namespace

Player* Player::instance(const Context& context) {
  static auto* player = new Player(context.memory, qApp);
  return player;
}

Player::Player(JsonFile& memory, QObject* parent) : QObject(parent), memory_(memory) {
  volume_ = std::clamp(memory_.value(u"volume"_s).toInt(volume_), 0, 100);
  isMuted_ = memory_.value(u"muted"_s).toBool();
  const auto prepare = [this](QTimer& timer, std::chrono::milliseconds after, auto method) {
    timer.setSingleShot(true);
    timer.setInterval(after);
    connect(&timer, &QTimer::timeout, this, method);
  };
  prepare(start_, kStart, &Player::makePictures);
  prepare(rest_, kRest, [this] { seek(seeks_.ask(target_)); });
  prepare(letGo_, kLetGo, &Player::stopScrubbing);
  prepare(giveUp_, kGiveUp, &Player::finishSeek);
  prepare(release_, kRelease, &Player::release);
  // While there still is a program around it.
  connect(qApp, &QCoreApplication::aboutToQuit, this, &Player::release);
}

bool Player::startMpv() {
  if (handle_) return true;
  handle_ = createMpv();
  if (!handle_) return false;
  mpv_observe_property(handle_.get(), 0, "time-pos", MPV_FORMAT_DOUBLE);
  mpv_observe_property(handle_.get(), 0, "duration", MPV_FORMAT_DOUBLE);
  mpv_observe_property(handle_.get(), 0, "eof-reached", MPV_FORMAT_FLAG);
  mpv_observe_property(handle_.get(), 0, "core-idle", MPV_FORMAT_FLAG);
  mpv_set_wakeup_callback(
      handle_.get(),
      [](void* self) {
        QMetaObject::invokeMethod(static_cast<Player*>(self), &Player::drain, Qt::QueuedConnection);
      },
      this);
  set("volume", static_cast<double>(volume_));
  set("mute", isMuted_);
  setBackground(background_);
  return true;
}

// What decodes on the graphics card keeps hundreds of megabytes for as long as it exists.
void Player::release() {
  start_.stop();
  pictures_.reset();
  canDraw_ = false;
  Q_EMIT pictureChanged();
  if (handle_) mpv_set_wakeup_callback(handle_.get(), nullptr, nullptr);
  handle_.reset();
}

Player::~Player() {
  release();
}

void Player::open(const QObject* owner, const QByteArray& path, bool hasPicture, bool isPreparation) {
  if (isPreparation && isInUse_ && owner_ != owner) return;
  isInUse_ = !isPreparation;
  if (owner_ == owner) {
    load();
    return;
  }
  if (!startMpv()) {
    Q_EMIT failed(u"mpv does not start."_s);
    return;
  }
  release_.stop();
  if (pictures_) pictures_->forget();
  setView(1, 0, 0);
  owner_ = owner;
  path_ = path;
  hasPicture_ = hasPicture;
  isOpen_ = false;
  isLoadingAsked_ = false;
  expectedEntry_ = -1;
  position_ = 0;
  isAtEnd_ = false;
  seeks_.reset();
  isScrubbing_ = false;
  setPlaying(false);
  Q_EMIT scrubbingChanged();
  Q_EMIT moved();
  load();
}

void Player::load() {
  // Without something to draw on, mpv would open a video as if it only had sound.
  if (owner_ == nullptr || isLoadingAsked_) return;
  if (hasPicture_ && !pictures_) start_.start(isInUse_ ? kStart : kStartUnseen);
  if (hasPicture_ && !canDraw_) return;
  isLoadingAsked_ = true;
  command({"loadfile", path_, "replace"});
}

void Player::makePictures() {
  pictures_ = std::make_unique<PictureMaker>(handle_);
  pictures_->setSize(pictureSize_);
  connect(pictures_.get(), &PictureMaker::created, this, [this] {
    canDraw_ = true;
    load();
  });
  connect(pictures_.get(), &PictureMaker::drawn, this, &Player::pictureChanged);
  connect(pictures_.get(), &PictureMaker::reached, this, &Player::arrive);
}

void Player::arrive() {
  if (owner_ == nullptr || currentEntry_ != expectedEntry_) return;
  if (!isOpen_) {
    isOpen_ = true;
    Q_EMIT opened();
  } else if (seeks_.isBusy()) {
    finishSeek();
  }
}

void Player::showStill(const QImage& still) {
  if (pictures_ && isLate()) pictures_->showStill(still);
}

void Player::setPictureSize(const QSize& pixels) {
  pictureSize_ = pixels;
  if (pictures_) pictures_->setSize(pixels);
}

void Player::close(const QObject* owner) {
  if (owner_ != owner || owner == nullptr) return;
  owner_ = nullptr;
  isInUse_ = false;
  isOpen_ = false;
  expectedEntry_ = -1;
  start_.stop();
  rest_.stop();
  letGo_.stop();
  giveUp_.stop();
  setPlaying(false);
  setAdvancing(false);
  command({"stop"});
  if (pictures_) pictures_->forget();
  release_.start();
}

void Player::setPlaying(bool playing) {
  if (playing && isAtEnd_ && !isScrubbing_) {
    isAtEnd_ = false;
    position_ = 0;
    command({"seek", "0", "absolute+exact"});
    Q_EMIT moved();
  }
  set("pause", !playing || isScrubbing_);
  if (isPlaying_ == playing) return;
  isPlaying_ = playing;
  Q_EMIT playingChanged();
}

double Player::position() const {
  if (isScrubbing_ || !isAdvancing_) return isScrubbing_ ? target_ : position_;
  const double since = static_cast<double>(sincePosition_.nsecsElapsed()) / 1e9;
  const double now = position_ + std::min(since, kLongestGuess);
  return duration_ > 0 ? std::min(now, duration_) : now;
}

void Player::setDuration(double seconds) {
  if (duration_ == seconds) return;
  duration_ = seconds;
  Q_EMIT durationChanged();
}

void Player::startScrubbing() {
  letGo_.stop();
  if (isScrubbing_) return;
  target_ = position();
  isScrubbing_ = true;
  seeks_.reset();
  set("pause", true);
  Q_EMIT scrubbingChanged();
}

void Player::scrubTo(double seconds) {
  if (!isScrubbing_) return;
  target_ = std::clamp(seconds, 0.0, std::max(0.0, duration_));
  Q_EMIT moved();
  rest_.start();
}

void Player::stopScrubbing() {
  if (!isScrubbing_) return;
  rest_.stop();
  letGo_.stop();
  if (seeks_.isBusy() || sought_ != target_) seek(seeks_.ask(target_));
  position_ = target_;
  isAtEnd_ = duration_ > 0 && target_ >= duration_;
  isScrubbing_ = false;
  if (isAtEnd_) setPlaying(false);
  set("pause", !isPlaying_);
  Q_EMIT scrubbingChanged();
}

void Player::scrubBy(double seconds) {
  startScrubbing();
  scrubTo(target_ + seconds);
  letGo_.start();
}

void Player::seek(std::optional<double> to) {
  if (!to) return;
  sought_ = *to;
  const double last = duration_ > 0 ? std::max(0.0, duration_ - kLastPicture) : *to;
  command({"seek", QByteArray::number(std::min(sought_, last), 'f', 6), "absolute+exact"});
  giveUp_.start();
}

void Player::finishSeek() {
  giveUp_.stop();
  const auto next = seeks_.finish();
  seek(next);
  // Else the pointer has moved on already.
  if (!next && (!isScrubbing_ || sought_ == target_) && pictures_) pictures_->showVideo();
}

void Player::setVolume(int percent) {
  percent = std::clamp(percent, 0, 100);
  if (percent == volume_ && !isMuted_) return;
  volume_ = percent;
  set("volume", static_cast<double>(volume_));
  memory_.setValue(u"volume"_s, volume_);
  setMuted(false);
  Q_EMIT volumeChanged();
}

void Player::setMuted(bool muted) {
  if (muted == isMuted_) return;
  isMuted_ = muted;
  set("mute", muted);
  memory_.setValue(u"muted"_s, muted);
  Q_EMIT volumeChanged();
}

void Player::setView(double zoom, double shiftX, double shiftY) {
  set("video-zoom", std::log2(std::max(zoom, 1e-3)));
  set("video-pan-x", shiftX);
  set("video-pan-y", shiftY);
}

void Player::setBackground(const QColor& color) {
  background_ = color;
  if (!handle_) return;
  const QByteArray name = color.name(QColor::HexRgb).toLatin1();
  const char* value = name.constData();
  mpv_set_property_async(handle_.get(), 0, "background-color", MPV_FORMAT_STRING, static_cast<void*>(&value));
}

void Player::command(std::initializer_list<QByteArray> words) {
  if (!handle_) return;
  std::vector<const char*> list;
  list.reserve(words.size() + 1);
  for (const QByteArray& word : words)
    list.push_back(word.constData());
  list.push_back(nullptr);
  mpv_command_async(handle_.get(), 0, list.data());
}

void Player::set(const char* property, double value) {
  if (handle_) mpv_set_property_async(handle_.get(), 0, property, MPV_FORMAT_DOUBLE, &value);
}

void Player::set(const char* property, bool value) {
  int flag = value ? 1 : 0;
  if (handle_) mpv_set_property_async(handle_.get(), 0, property, MPV_FORMAT_FLAG, &flag);
}

void Player::setAdvancing(bool advancing) {
  if (isAdvancing_ && !advancing) position_ = position();
  isAdvancing_ = advancing;
  sincePosition_.start();
}

void Player::drain() {
  while (handle_) {
    const mpv_event* event = mpv_wait_event(handle_.get(), 0);
    if (event->event_id == MPV_EVENT_NONE) return;
    take(*event);
  }
}

void Player::take(const mpv_event& event) {
  switch (event.event_id) {
    case MPV_EVENT_COMMAND_REPLY: {
      // Only loadfile answers with something: the number of its entry.
      const auto* reply = static_cast<const mpv_event_command*>(event.data);
      if (event.error < 0 || reply == nullptr || reply->result.format != MPV_FORMAT_NODE_MAP) return;
      const mpv_node_list& list = *reply->result.u.list;
      for (int i = 0; i < list.num; ++i)
        if (qstrcmp(list.keys[i], "playlist_entry_id") == 0 && owner_ != nullptr)
          expectedEntry_ = list.values[i].u.int64;
      return;
    }
    case MPV_EVENT_START_FILE:
      currentEntry_ = static_cast<const mpv_event_start_file*>(event.data)->playlist_entry_id;
      return;
    case MPV_EVENT_PLAYBACK_RESTART:
      if (owner_ == nullptr || currentEntry_ != expectedEntry_) return;
      trace::event("picture");
      // Reports back once the picture is drawn.
      if (hasPicture_ && pictures_)
        pictures_->sync();
      else
        arrive();
      return;
    case MPV_EVENT_END_FILE: {
      const auto* end = static_cast<const mpv_event_end_file*>(event.data);
      if (owner_ != nullptr && end->playlist_entry_id == expectedEntry_ &&
          end->reason == MPV_END_FILE_REASON_ERROR)
        Q_EMIT failed(QString::fromUtf8(mpv_error_string(end->error)));
      return;
    }
    case MPV_EVENT_PROPERTY_CHANGE:
      takeProperty(*static_cast<const mpv_event_property*>(event.data));
      return;
    default:
      return;
  }
}

void Player::takeProperty(const mpv_event_property& property) {
  if (owner_ == nullptr || currentEntry_ != expectedEntry_ || property.format == MPV_FORMAT_NONE) return;
  const QByteArrayView name(property.name);
  if (name == "time-pos") {
    if (isScrubbing_ || seeks_.isBusy()) return;  // old news
    const double seconds = *static_cast<const double*>(property.data);
    // The picture that is shown started a little earlier than where someone has gone to.
    if (!isPlaying_ && std::abs(seconds - position_) < kPictureLength) return;
    position_ = seconds;
    sincePosition_.start();
    Q_EMIT moved();
  } else if (name == "duration") {
    if (const double seconds = *static_cast<const double*>(property.data); seconds > 0) setDuration(seconds);
  } else if (name == "core-idle") {
    setAdvancing(*static_cast<const int*>(property.data) == 0);
  } else if (name == "eof-reached") {
    isAtEnd_ = *static_cast<const int*>(property.data) != 0;
    if (isAtEnd_ && !isScrubbing_ && isPlaying_) {
      position_ = duration_;
      setPlaying(false);
      Q_EMIT moved();
    }
  }
}

}  // namespace peek
