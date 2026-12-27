#include "mesh/MeshFile.hpp"

#include <QFile>
#include <array>
#include <cmath>
#include <cstring>
#include <utility>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr std::array<char, 8> kMagic = {'P', 'K', 'M', 'E', 'S', 'H', '1', '\n'};
constexpr std::int64_t kAlignment = 16;

struct Header {
  std::array<char, 8> magic = kMagic;
  std::int64_t vertices = 0;
  std::int64_t colors = 0;
  std::int64_t edges = 0;
  std::int64_t parts = 1;
  double surface = 0;
  double volume = 0;
  std::array<float, 3> low{};
  std::array<float, 3> high{};
  std::int64_t isClosed = 0;
  std::int64_t unused = 0;
};

static_assert(sizeof(Header) % kAlignment == 0 && std::is_trivially_copyable_v<Header>);

constexpr std::int64_t aligned(std::int64_t size) {
  return (size + kAlignment - 1) / kAlignment * kAlignment;
}

template <typename Value>
bool append(QFile& file, std::span<const Value> values) {
  static constexpr std::array<char, kAlignment> kZeros{};
  const auto size = static_cast<std::int64_t>(values.size_bytes());
  const std::int64_t rest = aligned(size) - size;
  return file.write(reinterpret_cast<const char*>(values.data()), size) == size &&
         file.write(kZeros.data(), rest) == rest;
}

// Takes the next array from the file. Nothing if there is not that much in it.
template <typename Value>
bool take(const uchar* data, std::int64_t size, std::int64_t& at, std::int64_t count,
          std::span<const Value>& values) {
  constexpr auto kSize = static_cast<std::int64_t>(sizeof(Value));
  if (count < 0 || count > (size - at) / kSize) return false;
  values = {reinterpret_cast<const Value*>(data + at), static_cast<std::size_t>(count)};
  at += aligned(count * kSize);
  return true;
}

Error broken() {
  return {.kind = Error::Kind::kInternal, .detail = u"The converted mesh is damaged."_s};
}

}  // namespace

bool MeshFile::write(const QString& path, const Mesh& mesh) {
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly)) return false;
  Header header;
  header.vertices = std::ssize(mesh.vertices);
  header.colors = std::ssize(mesh.colors);
  header.edges = std::ssize(mesh.edges);
  header.parts = mesh.parts;
  header.surface = mesh.surface;
  header.volume = mesh.volume;
  header.isClosed = mesh.isClosed ? 1 : 0;
  header.low = {mesh.bounds.low.x(), mesh.bounds.low.y(), mesh.bounds.low.z()};
  header.high = {mesh.bounds.high.x(), mesh.bounds.high.y(), mesh.bounds.high.z()};
  return append(file, std::span<const Header>(&header, 1)) && append(file, mesh.vertices) &&
         append(file, mesh.colors) && append(file, mesh.edges) && file.flush();
}

Result<Mesh> MeshFile::open(const QString& path) {
  auto file = std::make_shared<QFile>(path);
  if (!file->open(QIODevice::ReadOnly))
    return std::unexpected(Error{.kind = Error::Kind::kNotFound, .detail = file->errorString()});
  const std::int64_t size = file->size();
  if (std::cmp_less(size, sizeof(Header))) return std::unexpected(broken());
  const uchar* data = file->map(0, size);
  if (data == nullptr) return std::unexpected(broken());

  Header header;
  std::memcpy(&header, data, sizeof(header));
  Mesh mesh;
  std::int64_t at = sizeof(header);
  if (header.magic != kMagic || header.vertices % 3 != 0 ||
      (header.colors != 0 && header.colors != header.vertices) ||
      !take(data, size, at, header.vertices, mesh.vertices) ||
      !take(data, size, at, header.colors, mesh.colors) || !take(data, size, at, header.edges, mesh.edges))
    return std::unexpected(broken());
  mesh.memory = std::move(file);
  mesh.parts = header.parts;
  mesh.surface = header.surface;
  mesh.volume = header.volume;
  mesh.isClosed = header.isClosed != 0;
  mesh.bounds.low = {header.low[0], header.low[1], header.low[2]};
  mesh.bounds.high = {header.high[0], header.high[1], header.high[2]};
  const QVector3D extent = mesh.bounds.size();
  if (mesh.bounds.isEmpty() || !std::isfinite(extent.x() + extent.y() + extent.z()))
    return std::unexpected(broken());
  return mesh;
}

}  // namespace peek
