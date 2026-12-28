#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <cstdint>
#include <optional>
#include <variant>

// One line of JSON per message; see "Protocol" in docs/spec/architecture.md.
namespace peek::ipc {

inline constexpr int kVersion = 1;
inline constexpr qsizetype kMaxLine = 1'000'000;

struct Hello {
  bool fromThunar = false;
  int version = 0;
};

// Where a file is among all that its view shows.
struct Place {
  qint64 index = 0;
  qint64 count = 0;  // 0 if it is not known

  bool operator==(const Place&) const = default;
};

struct Selection {
  std::uint64_t view = 0;
  QList<QByteArray> uris;
  Place place = {};
};

struct Preview {
  std::optional<std::uint64_t> view;  // none from the command line
  QList<QByteArray> uris;
  std::int64_t timeNs = 0;
  Place place = {};
};

struct Gone {
  std::uint64_t view = 0;
};

struct StateRequest {};

struct QuitRequest {};

using ToDaemon = std::variant<Hello, Selection, Preview, Gone, StateRequest, QuitRequest>;

// Nothing for types that this version does not know, and for lines that make no sense.
std::optional<ToDaemon> parse(const QByteArray& line);

QByteArray encode(const Hello& message);
QByteArray encode(const Preview& message);

struct Move {
  int dx = 0;
  int dy = 0;
  bool wrap = false;  // the first file comes after the last one

  bool operator==(const Move&) const = default;
};

QByteArray encodeMove(std::uint64_t view, Move move);
QByteArray encodeEnter(std::uint64_t view, const QByteArray& uri);
// What to do with the window of a view: "close", "hide", "show".
QByteArray encodeForWindow(QLatin1StringView type, std::uint64_t view);
QByteArray encodeCommand(QLatin1StringView type);  // "state", "quit"
QByteArray encodeObject(const QJsonObject& object);

// Cuts a stream of bytes into lines.
class LineReader {
 public:
  // The finished lines, or nothing when a line got too long and the connection should be closed.
  std::optional<QList<QByteArray>> feed(const QByteArray& bytes);

 private:
  QByteArray rest_;
};

}  // namespace peek::ipc
