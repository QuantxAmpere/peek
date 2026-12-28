#include "ipc/Protocol.hpp"

#include <QJsonArray>
#include <QJsonDocument>

namespace peek::ipc {
namespace {

using Qt::StringLiterals::operator""_L1;

std::optional<std::uint64_t> viewOf(const QJsonObject& object) {
  const QJsonValue view = object.value("view"_L1);
  if (!view.isDouble() || view.toInteger(-1) < 0) return std::nullopt;
  return static_cast<std::uint64_t>(view.toInteger());
}

QList<QByteArray> urisOf(const QJsonObject& object) {
  QList<QByteArray> uris;
  const QJsonArray values = object.value("uris"_L1).toArray();
  for (const QJsonValue uri : values) {
    if (uri.isString() && !uri.toString().isEmpty()) uris.append(uri.toString().toUtf8());
  }
  return uris;
}

// Nothing from the command line and from a plugin that is older than this.
Place placeOf(const QJsonObject& object) {
  const Place place{.index = object.value("index"_L1).toInteger(-1), .count = object.value("count"_L1).toInteger()};
  return place.index >= 0 && place.index < place.count ? place : Place();
}

QJsonArray toArray(const QList<QByteArray>& uris) {
  QJsonArray array;
  for (const QByteArray& uri : uris)
    array.append(QString::fromUtf8(uri));
  return array;
}

QJsonValue number(std::uint64_t value) {
  return static_cast<qint64>(value);
}

}  // namespace

std::optional<ToDaemon> parse(const QByteArray& line) {
  const QJsonDocument document = QJsonDocument::fromJson(line);
  if (!document.isObject()) return std::nullopt;
  const QJsonObject object = document.object();
  const QString type = object.value("type"_L1).toString();
  if (type == "hello"_L1) {
    return Hello{.fromThunar = object.value("role"_L1).toString() == "thunar"_L1, .version = object.value("version"_L1).toInt()};
  }
  if (type == "preview"_L1) {
    const QList<QByteArray> uris = urisOf(object);
    if (uris.isEmpty()) return std::nullopt;
    return Preview{.view = viewOf(object), .uris = uris, .timeNs = object.value("time"_L1).toInteger(), .place = placeOf(object)};
  }
  if (type == "state"_L1) return StateRequest{};
  if (type == "quit"_L1) return QuitRequest{};

  const auto view = viewOf(object);
  if (!view) return std::nullopt;
  if (type == "selection"_L1) return Selection{.view = *view, .uris = urisOf(object), .place = placeOf(object)};
  if (type == "gone"_L1) return Gone{.view = *view};
  return std::nullopt;
}

QByteArray encode(const Hello& message) {
  return encodeObject({{"type"_L1, "hello"_L1}, {"role"_L1, message.fromThunar ? "thunar"_L1 : "cli"_L1}, {"version"_L1, message.version}});
}

QByteArray encode(const Preview& message) {
  return encodeObject({{"type"_L1, "preview"_L1}, {"view"_L1, message.view ? number(*message.view) : QJsonValue()}, {"uris"_L1, toArray(message.uris)}, {"time"_L1, qint64{message.timeNs}}});
}

QByteArray encodeMove(std::uint64_t view, Move move) {
  return encodeObject({{"type"_L1, "move"_L1}, {"view"_L1, number(view)}, {"dx"_L1, move.dx}, {"dy"_L1, move.dy}, {"wrap"_L1, move.wrap ? 1 : 0}});
}

QByteArray encodeEnter(std::uint64_t view, const QByteArray& uri) {
  return encodeObject({{"type"_L1, "enter"_L1}, {"view"_L1, number(view)}, {"uri"_L1, QString::fromUtf8(uri)}});
}

QByteArray encodeForWindow(QLatin1StringView type, std::uint64_t view) {
  return encodeObject({{"type"_L1, type}, {"view"_L1, number(view)}});
}

QByteArray encodeCommand(QLatin1StringView type) {
  return encodeObject({{"type"_L1, type}});
}

QByteArray encodeObject(const QJsonObject& object) {
  return QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
}

std::optional<QList<QByteArray>> LineReader::feed(const QByteArray& bytes) {
  QList<QByteArray> lines;
  qsizetype start = 0;
  while (true) {
    const qsizetype end = bytes.indexOf('\n', start);
    const qsizetype length = (end < 0 ? bytes.size() : end) - start;
    if (rest_.size() + length > kMaxLine) return std::nullopt;
    rest_.append(bytes.constData() + start, length);
    if (end < 0) return lines;
    lines.append(std::exchange(rest_, {}));
    start = end + 1;
  }
}

}  // namespace peek::ipc
