#include "viewers/gcode/GcodeParser.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <numbers>
#include <string_view>

#include "viewers/gcode/GcodeNumbers.hpp"
#include "viewers/gcode/LineTypes.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;
using std::chrono_literals::operator""ms;

constexpr std::size_t kLinesPerChunk = 120'000;
constexpr auto kPublishEvery = 30ms;
constexpr int kLinesPerLook = 4096;  // how often it looks at the clock and whether to stop
constexpr double kArcError = 0.02;   // mm
constexpr double kSameLayer = 0.04;  // mm
constexpr double kCutWidth = 0.4;    // mm
constexpr std::int64_t kMostLines = 40'000'000;

bool isSpace(char each) {
  return each == ' ' || each == '\t' || each == '\r';
}

std::string_view trimmed(const char* at, const char* end) {
  while (at != end && isSpace(*at))
    ++at;
  while (at != end && isSpace(end[-1]))
    --end;
  return {at, static_cast<std::size_t>(end - at)};
}

double numberIn(std::string_view text) {
  const char* at = text.data();
  double number = 0;
  while (at != text.data() + text.size() && isSpace(*at))
    ++at;
  return readNumber(at, text.data() + text.size(), number) ? number : 0;
}

std::uint16_t whole(double value) {
  return static_cast<std::uint16_t>(std::lrint(std::clamp(value, 0.0, 65535.0)));
}

bool isLayerComment(std::string_view text) {
  return text == "LAYER_CHANGE" || text == "CHANGE_LAYER" || text.starts_with("LAYER:");
}

}  // namespace

GcodeParser::GcodeParser(const QByteArray& text, const GcodeComments& comments, std::stop_token stop)
    : text_(text),
      comments_(comments),
      stop_(std::move(stop)),
      plasticArea_(comments.filamentDiameter * comments.filamentDiameter * std::numbers::pi / 4) {
  const bool hasMarks =
      text.contains(";LAYER_CHANGE") || text.contains("; CHANGE_LAYER") || text.contains(";LAYER:");
  mark_ = hasMarks ? LayerMark::kComment : LayerMark::kNone;
}

Result<GcodeModel> GcodeParser::parse(const Publish& publish) {
  if (!run(publish)) return std::unexpected(Error{.kind = Error::Kind::kCancelled, .detail = {}});
  if (model_.lines == 0) {
    // Nothing for a printer; perhaps for a mill or a laser.
    GcodeParser other(text_, comments_, stop_);
    other.isCut_ = true;
    other.mark_ = LayerMark::kNone;
    if (!other.run(publish)) return std::unexpected(Error{.kind = Error::Kind::kCancelled, .detail = {}});
    model_ = std::move(other.model_);
    allBounds_ = other.allBounds_;
  }
  if (model_.lines == 0)
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = u"It moves nothing."_s});
  if (model_.bounds.isEmpty()) model_.bounds = allBounds_;
  model_.isDone = true;
  return std::move(model_);
}

bool GcodeParser::run(const Publish& publish) {
  chunk_ = std::make_shared<GcodeChunk>();
  const char* at = text_.constData();
  const char* end = at + text_.size();
  auto published = std::chrono::steady_clock::now();
  int sinceLook = 0;
  while (at < end) {
    const auto* newline = static_cast<const char*>(std::memchr(at, '\n', static_cast<std::size_t>(end - at)));
    const char* stop = newline == nullptr ? end : newline;
    readLine(at, stop);
    at = stop + 1;

    if (chunk_->lines.size() >= kLinesPerChunk) closeChunk();
    if (++sinceLook < kLinesPerLook) continue;
    sinceLook = 0;
    if (stop_.stop_requested()) return false;
    const auto now = std::chrono::steady_clock::now();
    if (now - published < kPublishEvery || !publish || model_.lines == 0) continue;
    published = now;
    closeChunk();
    publish(model_, static_cast<double>(at - text_.constData()) /
                        static_cast<double>(std::max<qsizetype>(1, text_.size())));
    if (model_.lines > kMostLines) break;
  }
  closeChunk();
  return true;
}

void GcodeParser::readLine(const char* at, const char* end) {
  while (at != end && isSpace(*at))
    ++at;
  if (at == end) return;
  if (*at == ';') {
    readComment(at + 1, end);
    return;
  }
  // Numbered lines: "N12 G1 X3"
  if (*at == 'N' || *at == 'n') {
    const char* next = at + 1;
    double number = 0;
    if (readNumber(next, end, number)) at = next;
    while (at != end && isSpace(*at))
      ++at;
    if (at == end) return;
  }
  if (*at == 'S' && end - at > 18 && std::string_view(at, 18) == "SET_VELOCITY_LIMIT") {
    readLimit(at + 18, end);
    return;
  }
  // A line of a mill can have several commands: "G0 G90 X1 Y2".
  while (at != end) {
    const char letter = static_cast<char>(*at & ~0x20);
    if (letter != 'G' && letter != 'M' && letter != 'T') return;
    ++at;
    double number = 0;
    if (!readNumber(at, end, number)) return;
    const Words words = readWords(at, end);
    readCommand(letter, static_cast<int>(number), words);
  }
}

// Up to the next command, a comment or something else.
GcodeParser::Words GcodeParser::readWords(const char*& at, const char* end) {
  Words words;
  while (true) {
    while (at != end && isSpace(*at))
      ++at;
    if (at == end) return words;
    const char letter = static_cast<char>(*at & ~0x20);
    if (letter == 'G' || letter == 'M' || letter == 'T') return words;
    if (letter < 'A' || letter > 'Z') {
      at = end;
      return words;
    }
    ++at;
    double number = 0;
    if (!readNumber(at, end, number)) continue;  // "X" alone: as if it was not there
    words.value[letter - 'A'] = number;
    words.known |= 1U << static_cast<unsigned int>(letter - 'A');
  }
}

void GcodeParser::readComment(const char* at, const char* end) {
  const std::string_view text = trimmed(at, end);
  if (text.empty()) return;
  if (isLayerComment(text)) {
    isLayerDue_ = true;
    hasSeenMark_ = true;
    return;
  }
  const auto after = [&](std::string_view start) {
    return trimmed(text.data() + start.size(), text.data() + text.size());
  };
  if (text.starts_with("TYPE:")) {
    type_ = lineTypeFrom(after("TYPE:"));
  } else if (text.starts_with("FEATURE:")) {
    type_ = lineTypeFrom(after("FEATURE:"));
  } else if (text.starts_with("WIDTH:")) {
    width_ = numberIn(after("WIDTH:"));
  } else if (text.starts_with("LINE_WIDTH:")) {
    width_ = numberIn(after("LINE_WIDTH:"));
  } else if (text.starts_with("HEIGHT:")) {
    height_ = numberIn(after("HEIGHT:"));
  } else if (text.starts_with("LAYER_HEIGHT:")) {
    height_ = numberIn(after("LAYER_HEIGHT:"));
  }
}

// Klipper: "SET_VELOCITY_LIMIT ACCEL=5000 …"
void GcodeParser::readLimit(const char* at, const char* end) {
  const std::string_view text(at, static_cast<std::size_t>(end - at));
  const std::size_t place = text.find(" ACCEL=");
  if (place == std::string_view::npos) return;
  const double value = numberIn(text.substr(place + 7));
  if (value > 0) acceleration_ = value;
}

void GcodeParser::readCommand(char letter, int number, const Words& words) {
  if (letter == 'T') {
    // Bambu uses large numbers for something else.
    if (number >= 0 && number < 64) {
      tool_ = number;
      model_.tools = std::max(model_.tools, number + 1);
    }
    return;
  }
  if (letter == 'M') {
    switch (number) {
      case 82:
        isPlasticAbsolute_ = true;
        break;
      case 83:
        isPlasticAbsolute_ = false;
        break;
      case 106:
        // P2 and more are other fans of the printer.
        if (words.at('P') < 2)
          fan_ = static_cast<int>(std::lrint(std::clamp(words.at('S', 255), 0.0, 255.0) / 2.55));
        break;
      case 107:
        fan_ = 0;
        break;
      case 204: {
        const double value = words.at('S', words.at('P'));
        if (value > 0) acceleration_ = value;
        break;
      }
      default:
        break;
    }
    return;
  }
  switch (number) {
    case 0:
    case 1:
      if (words.has('F') && words.at('F') > 0) feed_ = words.at('F') * unit_ / 60;
      if (number == 0 && isCut_) {
        lineTo(target(words), 0, false);
      } else {
        move(words);
      }
      break;
    case 2:
    case 3:
      if (words.has('F') && words.at('F') > 0) feed_ = words.at('F') * unit_ / 60;
      arc(words, number == 2);
      break;
    case 4:
      // It waits.
      time_ += std::clamp((words.at('P') / 1000) + words.at('S'), 0.0, 3600.0);
      velocity_ = {};
      break;
    case 20:
      unit_ = 25.4;
      break;
    case 21:
      unit_ = 1;
      break;
    case 90:
      isAbsolute_ = true;
      isPlasticAbsolute_ = true;
      break;
    case 91:
      isAbsolute_ = false;
      isPlasticAbsolute_ = false;
      break;
    case 92:
      if (words.has('E')) plasticAt_ = words.at('E') * unit_;
      if (words.has('X')) origin_.x = position_.x - (words.at('X') * unit_);
      if (words.has('Y')) origin_.y = position_.y - (words.at('Y') * unit_);
      if (words.has('Z')) origin_.z = position_.z - (words.at('Z') * unit_);
      break;
    default:
      break;
  }
}

GcodeParser::Point GcodeParser::target(const Words& words) const {
  const auto along = [&](char letter, double now, double origin) {
    if (!words.has(letter)) return now;
    return isAbsolute_ ? origin + (words.at(letter) * unit_) : now + (words.at(letter) * unit_);
  };
  return {.x = along('X', position_.x, origin_.x),
          .y = along('Y', position_.y, origin_.y),
          .z = along('Z', position_.z, origin_.z)};
}

// How much filament goes in with this command, in millimeters.
double GcodeParser::extrusion(const Words& words) {
  if (!words.has('E')) return 0;
  const double value = words.at('E') * unit_;
  if (!isPlasticAbsolute_) return value;
  const double difference = value - plasticAt_;
  plasticAt_ = value;
  return difference;
}

void GcodeParser::move(const Words& words) {
  const double plastic = extrusion(words);
  lineTo(target(words), plastic, true);
}

void GcodeParser::arc(const Words& words, bool isClockwise) {
  const double plastic = extrusion(words);
  const Point to = target(words);
  const Point from = position_;
  double centerX = from.x + (words.at('I') * unit_);
  double centerY = from.y + (words.at('J') * unit_);
  if (words.has('R')) {
    // The center is on one of two sides of the line between both ends.
    const double x = to.x - from.x;
    const double y = to.y - from.y;
    const double length = std::hypot(x, y);
    const double radius = words.at('R') * unit_;
    if (length < 1e-9) return;
    const double height = std::sqrt(std::max(0.0, (radius * radius) - (length * length / 4)));
    const double side = (isClockwise ? 1 : -1) * (radius < 0 ? -1 : 1);
    centerX = from.x + (x / 2) + (side * height * y / length);
    centerY = from.y + (y / 2) - (side * height * x / length);
  }
  const double radius = std::hypot(from.x - centerX, from.y - centerY);
  const double begin = std::atan2(from.y - centerY, from.x - centerX);
  double sweep = std::atan2(to.y - centerY, to.x - centerX) - begin;
  if (isClockwise && sweep >= -1e-9) sweep -= 2 * std::numbers::pi;
  if (!isClockwise && sweep <= 1e-9) sweep += 2 * std::numbers::pi;
  if (!(radius > kArcError) || !std::isfinite(sweep)) {
    lineTo(to, plastic, true);
    return;
  }
  const double step = 2 * std::acos(1 - (kArcError / radius));
  const int steps = static_cast<int>(std::clamp(std::ceil(std::abs(sweep) / step), 1.0, 2000.0));
  for (int i = 1; i < steps; ++i) {
    const double part = static_cast<double>(i) / steps;
    const double angle = begin + (sweep * part);
    lineTo({.x = centerX + (radius * std::cos(angle)),
            .y = centerY + (radius * std::sin(angle)),
            .z = from.z + ((to.z - from.z) * part)},
           plastic / steps, true);
  }
  lineTo(to, plastic / steps, true);
}

// The way at full speed, and what changing the direction costs. The total is corrected by the slicer's own
// estimate later.
double GcodeParser::timeFor(const Point& to, double distance) {
  const double speed = std::max(feed_, 0.1);
  const Point velocity = {.x = (to.x - position_.x) / distance * speed,
                          .y = (to.y - position_.y) / distance * speed,
                          .z = (to.z - position_.z) / distance * speed};
  const double change =
      std::hypot(velocity.x - velocity_.x, velocity.y - velocity_.y, velocity.z - velocity_.z);
  velocity_ = velocity;
  // Short pieces never get to their speed.
  return std::max(distance / speed, std::min(distance / speed + (change / (2 * acceleration_)),
                                             2 * std::sqrt(distance / acceleration_) + (distance / speed)));
}

void GcodeParser::lineTo(const Point& to, double plastic, bool isFeed) {
  const double flat = std::hypot(to.x - position_.x, to.y - position_.y);
  const double distance = std::hypot(flat, to.z - position_.z);
  if (!std::isfinite(distance) || distance > 1e5) return;
  if (distance < 1e-6) {
    // Pulling the filament back takes a while, too.
    time_ += std::abs(plastic) / std::max(feed_, 0.1);
    velocity_ = {};
    return;
  }
  const double start = time_;
  const double seconds = timeFor(to, distance);
  time_ += seconds;
  const bool isLine = isCut_ ? isFeed : plastic > 0 && flat > 1e-6;
  if (isLine) {
    addLine(to, distance, plastic, start, seconds);
  } else {
    chunk_->travels.push_back(
        {.from = {static_cast<float>(position_.x), static_cast<float>(position_.y),
                  static_cast<float>(position_.z)},
         .to = {static_cast<float>(to.x), static_cast<float>(to.y), static_cast<float>(to.z)},
         .start = static_cast<float>(start),
         .duration = static_cast<float>(seconds)});
  }
  position_ = to;
  model_.seconds = static_cast<float>(time_);
}

void GcodeParser::beginLayer() {
  isLayerDue_ = false;
  // What comes before the print belongs to its first layer.
  const bool isFirst = model_.layers.empty() || (model_.layers.size() == 1 && !hasRealLines_);
  if (!isFirst || model_.layers.empty()) {
    model_.layers.push_back({.z = 0,
                             .height = 0,
                             .start = static_cast<float>(time_),
                             .end = static_cast<float>(time_),
                             .firstLine = model_.lines,
                             .lines = 0});
  }
  hasRealLines_ = false;
}

void GcodeParser::addLine(const Point& to, double distance, double plastic, double start, double seconds) {
  const bool isReal = hasSeenMark_ || mark_ == LayerMark::kNone;
  if (mark_ == LayerMark::kComment ? isLayerDue_ || model_.layers.empty()
                                   : model_.layers.empty() || (!isCut_ && to.z > layerZ_ + kSameLayer)) {
    beginLayer();
  }
  GcodeLayer& layer = model_.layers.back();
  if (isReal && !hasRealLines_) {
    hasRealLines_ = true;
    const double step = to.z - (model_.layers.size() > 1 ? layerZ_ : 0);
    if (step > 0.01 && step < 5) layerHeight_ = step;
    layerZ_ = to.z;
    layer.z = static_cast<float>(to.z);
  }
  if (layer.lines == 0) layer.start = static_cast<float>(start);

  const double height = height_ > 0 ? height_ : layerHeight_;
  const double volume = plastic * plasticArea_;
  double width = width_;
  if (width <= 0) width = isCut_ ? kCutWidth : std::clamp(volume / (distance * height), 0.05, 5.0);
  if (isReal) layer.height = static_cast<float>(height);

  const double middle = height / 2;
  const auto place = [&](const Point& point) {
    return std::array<float, 3>{static_cast<float>(point.x), static_cast<float>(point.y),
                                static_cast<float>(point.z - middle)};
  };
  chunk_->lines.push_back({.from = place(position_),
                           .to = place(to),
                           .width = whole(width * 1000),
                           .height = whole(height * 1000),
                           .start = static_cast<float>(start),
                           .duration = static_cast<float>(seconds)});
  chunk_->facts.push_back(
      {.type = type_,
       .tool = static_cast<std::uint8_t>(tool_),
       .fan = static_cast<std::uint8_t>(fan_),
       .speed = whole(feed_ * 10),
       .flow = whole(volume / seconds * 100),
       .layer = static_cast<std::uint16_t>(std::min<std::size_t>(model_.layers.size() - 1, 65535))});

  ++model_.lines;
  ++layer.lines;
  layer.end = static_cast<float>(start + seconds);
  model_.volume += volume;
  GcodeModel::Share& share = model_.shares[static_cast<std::size_t>(type_)];
  share.seconds += seconds;
  ++share.lines;
  Bounds& bounds = type_ == LineType::kOther ? allBounds_ : model_.bounds;
  bounds.add(QVector3D(static_cast<float>(position_.x), static_cast<float>(position_.y),
                       static_cast<float>(position_.z - height)));
  bounds.add(QVector3D(static_cast<float>(to.x), static_cast<float>(to.y), static_cast<float>(to.z)));
}

void GcodeParser::closeChunk() {
  if (chunk_->lines.empty()) return;
  for (const GcodeLine& line : chunk_->lines) {
    chunk_->bounds.add(QVector3D(line.from[0], line.from[1], line.from[2]));
    chunk_->bounds.add(QVector3D(line.to[0], line.to[1], line.to[2]));
  }
  model_.chunks.push_back(std::move(chunk_));
  chunk_ = std::make_shared<GcodeChunk>();
  chunk_->lines.reserve(8192);
  chunk_->facts.reserve(8192);
}

Bounds guessBounds(const QByteArray& text) {
  constexpr qsizetype kSamples = 64;
  constexpr qsizetype kSample = qsizetype{32} << 10;
  Bounds bounds;
  const qsizetype samples = std::clamp<qsizetype>(text.size() / kSample, 1, kSamples);
  for (qsizetype i = 0; i < samples; ++i) {
    const qsizetype from = samples == 1 ? 0 : (text.size() - kSample) / (samples - 1) * i;
    const qsizetype begin = i == 0 ? 0 : text.indexOf('\n', from) + 1;
    const GcodeComments none;
    // Only what it says itself counts: where the nozzle was before is not known.
    const QByteArray part = "M83\n" + text.sliced(begin, std::min(kSample, text.size() - begin));
    GcodeParser parser(part, none, {});
    const Result<GcodeModel> model = parser.parse({});
    if (!model) continue;
    bool isFirst = true;
    for (const auto& chunk : model->chunks) {
      for (std::size_t line = 0; line < chunk->lines.size(); ++line) {
        const GcodeLine& each = chunk->lines[line];
        if (isFirst && i > 0) {
          isFirst = false;
          continue;
        }
        if (i == 0 && chunk->facts[line].type == LineType::kOther) continue;
        // Moves up are rare, so there may be none in the sample.
        const float z = each.to[2] > 0 ? each.to[2] : 0;
        bounds.add(QVector3D(each.to[0], each.to[1], z));
      }
    }
  }
  return bounds;
}

std::int64_t GcodeModel::memoryCost() const {
  std::int64_t cost = 0;
  for (const GcodeChunks* all : {&chunks, &sketch}) {
    for (const auto& chunk : *all)
      cost += chunk->memoryCost();
  }
  return cost;
}

}  // namespace peek
