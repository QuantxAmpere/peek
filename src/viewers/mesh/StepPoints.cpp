#include "viewers/mesh/StepPoints.hpp"

#include <QElapsedTimer>
#include <QFile>
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>

namespace peek {
namespace {

using std::chrono_literals::operator""ms;

constexpr qint64 kChunk = qint64{4} * 1024 * 1024;
constexpr qint64 kTail = qint64{1024} * 1024;
constexpr qsizetype kLongest = 400;  // what may lie between the name of an entity and its end
constexpr auto kPublish = 30ms;
constexpr std::size_t kFarOut = 50;  // one of so many points is ignored on each side
constexpr QByteArrayView kPoint = "CARTESIAN_POINT";

// After the opening bracket that follows `at`. -1 if there is something else.
qsizetype afterBracket(QByteArrayView text, qsizetype at) {
  while (at < text.size() && (text[at] == ' ' || text[at] == '\n' || text[at] == '\r'))
    ++at;
  return at < text.size() && text[at] == '(' ? at + 1 : -1;
}

}  // namespace

std::optional<QVector3D> StepPoints::parse(QByteArrayView arguments) {
  // The name may have anything in it, also brackets. A quote inside is written twice.
  qsizetype at = arguments.indexOf('\'');
  if (at < 0) return std::nullopt;
  do {
    at = arguments.indexOf('\'', at + 1);
    if (at < 0 || at + 1 >= arguments.size()) return std::nullopt;
    if (arguments[at + 1] != '\'') break;
    ++at;
  } while (true);
  at = arguments.indexOf('(', at);
  if (at < 0) return std::nullopt;
  ++at;
  QVector3D point;
  for (int axis = 0; axis < 3; ++axis) {
    while (at < arguments.size() &&
           (arguments[at] == ' ' || arguments[at] == '\n' || arguments[at] == '\r' || arguments[at] == '+'))
      ++at;
    const char* const end = arguments.data() + arguments.size();
    float value = 0;
    const auto [rest, problem] = std::from_chars(arguments.data() + at, end, value);
    if (problem != std::errc() || !std::isfinite(value)) return std::nullopt;
    point[axis] = value;
    at = arguments.indexOf(axis < 2 ? ',' : ')', rest - arguments.data());
    if (at < 0) return std::nullopt;
    ++at;
  }
  return point;
}

std::optional<float> StepPoints::unitIn(QByteArrayView text) {
  constexpr std::array<std::pair<QByteArrayView, float>, 6> kUnits = {{{"'INCH'", 25.4F},
                                                                       {"'inch'", 25.4F},
                                                                       {"'FOOT'", 304.8F},
                                                                       {".MILLI.,.METRE.", 1},
                                                                       {".CENTI.,.METRE.", 10},
                                                                       {"$,.METRE.", 1000}}};
  for (const auto& [name, millimeters] : kUnits) {
    if (text.contains(name)) return millimeters;
  }
  return std::nullopt;
}

Bounds StepPoints::boundsOf(const std::vector<CloudPoint>& points) {
  Bounds bounds;
  if (points.empty()) return bounds;
  std::vector<float> places(points.size());
  const auto ignored = static_cast<std::ptrdiff_t>(points.size() / kFarOut);
  for (int axis = 0; axis < 3; ++axis) {
    std::ranges::transform(points, places.begin(),
                           [axis](const CloudPoint& point) { return point.from[axis]; });
    const auto low = places.begin() + ignored;
    std::ranges::nth_element(places, low);
    bounds.low[axis] = *low;
    const auto high = places.end() - 1 - ignored;
    std::ranges::nth_element(places, high);
    bounds.high[axis] = *high;
  }
  return bounds;
}

void StepPoints::scan(const QByteArray& path, const std::stop_token& stop,
                      const std::function<void(Cloud)>& publish) {
  QFile file(QFile::decodeName(path));
  if (!file.open(QIODevice::ReadOnly)) return;
  const qint64 size = file.size();
  // Programs write the units at the beginning or at the end.
  std::optional<float> unit;
  if (size > kChunk && file.seek(size - kTail)) {
    unit = unitIn(file.read(kTail));
    file.seek(0);
  }

  std::vector<CloudPoint> points;
  const auto send = [&] {
    const Bounds bounds = boundsOf(points);
    publish({.points = std::exchange(points, {}), .bounds = bounds});
  };
  QElapsedTimer sinceLast;
  sinceLast.start();
  QByteArray text;
  std::size_t seen = 0;
  std::size_t taken = 0;
  std::size_t each = 1;  // takes one of so many
  while (!stop.stop_requested() && taken < kMost) {
    const QByteArray more = file.read(kChunk);
    if (more.isEmpty()) break;
    const bool isFirst = text.isEmpty();
    text += more;
    if (!unit) unit = unitIn(text).value_or(1);
    if (isFirst) {
      const double parts = std::max(1.0, static_cast<double>(size) / static_cast<double>(more.size()));
      const double expected = static_cast<double>(text.count(kPoint)) * parts;
      each = std::max<std::size_t>(
          1, static_cast<std::size_t>(std::ceil(expected / static_cast<double>(kMost))));
    }
    // A point that is cut off here is whole in the next round.
    const qsizetype whole = file.atEnd() ? text.size() : std::max<qsizetype>(0, text.size() - kLongest);
    qsizetype next = 0;
    while (taken < kMost) {
      const qsizetype found = QByteArrayView(text).indexOf(kPoint, next);
      if (found < 0 || found >= whole) break;
      next = found + kPoint.size();
      if (seen++ % each != 0) continue;
      const qsizetype arguments = afterBracket(text, next);
      if (arguments < 0) continue;
      const auto point =
          parse(QByteArrayView(text).sliced(arguments, std::min(kLongest, text.size() - arguments)));
      if (!point) continue;
      points.push_back({.from = *point * *unit, .to = *point * *unit});
      ++taken;
      if (taken % 1024 == 0 && sinceLast.durationElapsed() > kPublish) {
        send();
        sinceLast.restart();
      }
    }
    text.remove(0, std::max(next, whole));
    if (text.isEmpty()) text = QByteArray(" ");  // not the first one any more
  }
  if (!points.empty()) send();
}

}  // namespace peek
