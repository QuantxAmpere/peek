#include "viewers/gcode/GcodePlayer.hpp"

#include <algorithm>
#include <cmath>

namespace peek {
namespace {

constexpr double kCold = 100;

double startOf(const GcodeLayer& layer) {
  return static_cast<double>(layer.start);
}

double endOf(const GcodeLayer& layer) {
  return static_cast<double>(layer.end);
}

// The chunk with the last line that has begun, and the line in it.
struct Place {
  const GcodeChunk* chunk = nullptr;
  std::size_t line = 0;
};

Place placeAt(const GcodeModel& model, float time) {
  auto chunk = std::ranges::upper_bound(model.chunks, time, {}, [](const auto& each) { return each->lines.front().start; });
  if (chunk == model.chunks.begin()) return {};
  --chunk;
  const auto& lines = (*chunk)->lines;
  const auto line = std::ranges::upper_bound(lines, time, {}, &GcodeLine::start);
  return {.chunk = chunk->get(), .line = static_cast<std::size_t>(line - lines.begin()) - 1};
}

template <typename Move>
QVector3D along(const Move& move, float time) {
  const float part = move.duration > 0 ? std::clamp((time - move.start) / move.duration, 0.0F, 1.0F) : 1;
  const QVector3D from(move.from[0], move.from[1], move.from[2]);
  const QVector3D to(move.to[0], move.to[1], move.to[2]);
  return from + (to - from) * part;
}

}  // namespace

GcodePlayer::GcodePlayer(QObject* parent) : QObject(parent) {
  connect(&clock_, &FrameClock::tick, this, &GcodePlayer::advance);
}

void GcodePlayer::setItem(QQuickItem* item) {
  if (clock_.item() == item) return;
  clock_.setItem(item);
  Q_EMIT itemChanged();
}

void GcodePlayer::setGcode(GcodeDocument* gcode) {
  if (gcode_ == gcode) return;
  if (gcode_) disconnect(gcode_, nullptr, this, nullptr);
  gcode_ = gcode;
  clock_.stop();
  time_ = 0;
  built_ = 0;
  until_.reset();
  cooled_ = kCold;
  setPlaying(false);
  isBuilding_ = false;
  setLowest(0);
  if (gcode_) connect(gcode_, &GcodeDocument::grown, this, &GcodePlayer::grow);
  Q_EMIT gcodeChanged();
  grow();
}

// There are more lines, or none any more.
void GcodePlayer::grow() {
  const GcodeModel* print = model();
  if (print == nullptr) {
    time_ = 0;
    built_ = 0;
    lowest_ = 0;
    Q_EMIT lowestChanged();
    setPlaying(false);
  } else if (!isBuilding_ && !isPlaying_ && built_ == 0) {
    if (isAnimated_) {
      isBuilding_ = true;
      cooled_ = 0;
      Q_EMIT playingChanged();
      clock_.start();
    } else {
      time_ = static_cast<double>(print->seconds);
      if (print->isDone) built_ = kBuilding;
    }
  }
  Q_EMIT changed();
}

void GcodePlayer::replay() {
  // Something that is being played moves anyway.
  if (model() == nullptr || !isAnimated_ || isPlaying_) return;
  // Interrupted while it was building, it still goes to the same place.
  if (!isBuilding_) until_ = isAtEnd() ? std::nullopt : std::optional(time_);
  isBuilding_ = true;
  built_ = 0;
  time_ = 0;
  cooled_ = 0;
  Q_EMIT playingChanged();
  Q_EMIT changed();
  clock_.start();
}

void GcodePlayer::finish() {
  isBuilding_ = false;
  built_ = kBuilding;
  setPlaying(false);
  cooled_ = kCold;
  if (model() != nullptr) show(static_cast<double>(model()->seconds));
  Q_EMIT playingChanged();
}

void GcodePlayer::show(double time) {
  time_ = time;
  Q_EMIT changed();
}

int GcodePlayer::layer() const {
  const GcodeModel* print = model();
  if (print == nullptr || print->layers.empty()) return 0;
  // The first moment of a layer still belongs to the one before.
  const auto next = std::ranges::lower_bound(print->layers, static_cast<float>(time_), {}, &GcodeLayer::start);
  return std::max(0, static_cast<int>(next - print->layers.begin()) - 1);
}

void GcodePlayer::setLayer(int layer) {
  const GcodeModel* print = model();
  if (print == nullptr || print->layers.empty()) return;
  isBuilding_ = false;
  built_ = kBuilding;
  const int last = static_cast<int>(print->layers.size()) - 1;
  layer = std::clamp(layer, 0, last);
  if (layer < lowest_) setLowest(layer);
  cooled_ = isPlaying_ ? 0 : kCold;
  // While it plays, it goes on from there.
  const GcodeLayer& there = print->layers[static_cast<std::size_t>(layer)];
  const double end = layer == last ? static_cast<double>(print->seconds) : endOf(there);
  show(isPlaying_ ? startOf(there) + 1e-3 : end);
  Q_EMIT playingChanged();
}

void GcodePlayer::setLowest(int layer) {
  const GcodeModel* print = model();
  const int most = print == nullptr ? 0 : static_cast<int>(print->layers.size()) - 1;
  layer = std::clamp(layer, 0, std::max(0, most));
  if (layer == lowest_) return;
  lowest_ = layer;
  Q_EMIT lowestChanged();
  if (print != nullptr && this->layer() < lowest_) setLayer(lowest_);
}

double GcodePlayer::part() const {
  const GcodeModel* print = model();
  if (print == nullptr || print->layers.empty()) return 0;
  const GcodeLayer& now = print->layers[static_cast<std::size_t>(layer())];
  const double length = endOf(now) - startOf(now);
  return length > 0 ? std::clamp((time_ - startOf(now)) / length, 0.0, 1.0) : 1;
}

void GcodePlayer::setPart(double part) {
  const GcodeModel* print = model();
  if (print == nullptr || print->layers.empty()) return;
  isBuilding_ = false;
  built_ = kBuilding;
  const GcodeLayer& now = print->layers[static_cast<std::size_t>(layer())];
  cooled_ = isPlaying_ ? 0 : kCold;
  // Not quite to the start, which would be the layer below.
  const double length = endOf(now) - startOf(now);
  show(startOf(now) + std::max(std::clamp(part, 0.0, 1.0) * length, std::min(1e-2, length)));
  Q_EMIT playingChanged();
}

bool GcodePlayer::isAtEnd() const {
  const GcodeModel* print = model();
  return print == nullptr || time_ >= static_cast<double>(print->seconds);
}

void GcodePlayer::setRate(double rate) {
  if (rate == rate_) return;
  rate_ = rate;
  Q_EMIT rateChanged();
}

double GcodePlayer::speed() const {
  const GcodeModel* print = model();
  if (print == nullptr) return 1;
  const auto whole = static_cast<double>(print->seconds);
  if (isBuilding_) return std::max(1.0, until_.value_or(whole) / std::max(0.01, gcode_->progress()) / kBuilding);
  if (rate_ <= 0) return std::max(1e-3, whole / kWhole);
  return rate_ / gcode_->timeScale();
}

void GcodePlayer::toggle() {
  const GcodeModel* print = model();
  if (print == nullptr) return;
  if (isBuilding_) {
    isBuilding_ = false;
    built_ = kBuilding;
  }
  if (isPlaying_) {
    setPlaying(false);
    return;
  }
  // From the beginning, if there is nothing left.
  if (isAtEnd()) show(static_cast<double>(print->chunks.front()->lines.front().start));
  cooled_ = 0;
  setPlaying(true);
  clock_.start();
}

void GcodePlayer::setPlaying(bool isPlaying) {
  if (isPlaying_ == isPlaying) return;
  isPlaying_ = isPlaying;
  Q_EMIT playingChanged();
}

// To the end of the next line, or of the one before.
void GcodePlayer::stepMove(int count) {
  const GcodeModel* print = model();
  if (print == nullptr || count == 0) return;
  isBuilding_ = false;
  built_ = kBuilding;
  setPlaying(false);
  cooled_ = kCold;
  const Place now = placeAt(*print, static_cast<float>(time_));
  if (now.chunk == nullptr) return;
  const auto chunk = std::ranges::find(print->chunks, now.chunk, [](const auto& each) { return each.get(); });
  auto at = static_cast<qint64>(now.line);
  // Rounded, because the end of a line and the start of the next one are the same moment, but not the same
  // number.
  const GcodeLine& line = now.chunk->lines[now.line];
  const float done = (static_cast<float>(time_) - line.start) / std::max(line.duration, 1e-6F);
  if (done < 0.01F) --at;
  // If a line is not at its end yet, that is the first step.
  if (count > 0 && done >= 0.01F && done < 0.99F) --count;
  at += count;
  auto index = chunk - print->chunks.begin();
  while (at < 0 && index > 0)
    at += std::ssize(print->chunks[static_cast<std::size_t>(--index)]->lines);
  while (at >= std::ssize(print->chunks[static_cast<std::size_t>(index)]->lines) && index + 1 < std::ssize(print->chunks))
    at -= std::ssize(print->chunks[static_cast<std::size_t>(index++)]->lines);
  const auto& lines = print->chunks[static_cast<std::size_t>(index)]->lines;
  at = std::clamp<qint64>(at, 0, std::ssize(lines) - 1);
  show(static_cast<double>(lines[static_cast<std::size_t>(at)].end()));
  Q_EMIT playingChanged();
}

std::optional<QVector3D> GcodePlayer::nozzle() const {
  const GcodeModel* print = model();
  if (print == nullptr) return std::nullopt;
  const auto time = static_cast<float>(time_);
  const Place place = placeAt(*print, time);
  if (place.chunk == nullptr) return std::nullopt;
  const GcodeLine& line = place.chunk->lines[place.line];
  if (time > line.end()) {
    // On the way to the next line. That move can be in the next chunk, too, but then it is only one frame.
    const auto& travels = place.chunk->travels;
    const auto next = std::ranges::upper_bound(travels, time, {}, &GcodeTravel::start);
    if (next != travels.begin() && std::prev(next)->start >= line.start) return along(*std::prev(next), time);
  }
  return along(line, time) + QVector3D(0, 0, static_cast<float>(line.height) / 2000);
}

void GcodePlayer::advance(double seconds) {
  const GcodeModel* print = model();
  if (print == nullptr) {
    clock_.stop();
    return;
  }
  const auto whole = static_cast<double>(print->seconds);
  if (isBuilding_) {
    built_ += seconds;
    const double part = std::min(1.0, built_ / kBuilding);
    const double eased = part * part * (3 - (2 * part));
    // What has not been read yet follows as soon as it is there.
    const double end = until_.value_or(whole);
    time_ = std::min(end, eased * end / std::max(0.01, gcode_->progress()));
    if (part >= 1 && print->isDone) {
      time_ = end;
      isBuilding_ = false;
      Q_EMIT playingChanged();
    }
  } else if (isPlaying_) {
    time_ = std::min(whole, time_ + (seconds * speed()));
    if (time_ >= whole) setPlaying(false);
  } else {
    cooled_ += seconds;
    if (cooled_ > kCooling) {
      cooled_ = kCold;
      clock_.stop();
    }
  }
  Q_EMIT changed();
}

}  // namespace peek
