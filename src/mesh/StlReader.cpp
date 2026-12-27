#include "mesh/StlReader.hpp"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstring>
#include <string_view>
#include <thread>
#include <vector>

#include "core/Parallel.hpp"
#include "mesh/MeshMeasure.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr std::int64_t kHeader = 84;
constexpr std::int64_t kRecord = 50;
constexpr std::int64_t kRecordsPerPart = 20'000;
constexpr std::int64_t kTextPerPart = std::int64_t{4} << 20;
constexpr std::int64_t kLongestFacet = 4096;  // characters
constexpr int kMostThreads = 8;

class File {
 public:
  explicit File(const QByteArray& path) : handle_(::open(path.constData(), O_RDONLY | O_CLOEXEC)) {}

  ~File() {
    if (handle_ >= 0) ::close(handle_);
  }

  Q_DISABLE_COPY_MOVE(File)

  bool isOpen() const { return handle_ >= 0; }

  std::int64_t size() const {
    struct stat info{};
    return ::fstat(handle_, &info) == 0 ? info.st_size : 0;
  }

  // Not mapped into memory, because a program that writes the file again would then crash this one. Returns
  // less than asked for at the end.
  std::int64_t read(std::int64_t offset, std::span<char> into) const {
    std::size_t done = 0;
    while (done < into.size()) {
      const ssize_t count =
          ::pread(handle_, into.data() + done, into.size() - done, offset + static_cast<std::int64_t>(done));
      if (count < 0 && errno == EINTR) continue;
      if (count <= 0) break;
      done += static_cast<std::size_t>(count);
    }
    return static_cast<std::int64_t>(done);
  }

 private:
  int handle_;
};

int threadCount() {
  return std::clamp(static_cast<int>(std::thread::hardware_concurrency()) / 2, 1, kMostThreads);
}

bool isFinite(QVector3D point) {
  return std::isfinite(point.x()) && std::isfinite(point.y()) && std::isfinite(point.z());
}

// False if the triangle makes no sense.
bool write(QVector3D a, QVector3D b, QVector3D c, MeshVertex* into, MeshMeasure& measure) {
  if (!isFinite(a) || !isFinite(b) || !isFinite(c)) return false;
  const std::uint32_t normal = packNormal(QVector3D::crossProduct(b - a, c - a));
  into[0] = {.x = a.x(), .y = a.y(), .z = a.z(), .normal = normal};
  into[1] = {.x = b.x(), .y = b.y(), .z = b.z(), .normal = normal};
  into[2] = {.x = c.x(), .y = c.y(), .z = c.z(), .normal = normal};
  measure.add(a, b, c);
  return true;
}

Mesh finish(std::shared_ptr<MeshVertex[]> memory, std::size_t count, std::span<const MeshMeasure> measures) {
  Mesh mesh;
  mesh.vertices = {memory.get(), count};
  mesh.memory = std::move(memory);
  MeshMeasure all;
  for (const MeshMeasure& each : measures)
    all.add(each);
  all.writeTo(mesh);
  return mesh;
}

Result<Mesh> readBinary(const File& file, std::int64_t triangles, const std::stop_token& stop) {
  const auto count = static_cast<std::size_t>(triangles) * 3;
  // Not filled with zeros first: the threads that write it are also the ones that get the memory from the
  // system.
  auto memory = std::make_shared_for_overwrite<MeshVertex[]>(count);
  const auto parts = static_cast<int>((triangles + kRecordsPerPart - 1) / kRecordsPerPart);
  std::vector<MeshMeasure> measures(static_cast<std::size_t>(parts));
  std::atomic<bool> isCut = false;
  inParallel(parts, threadCount(), [&](int part) {
    if (stop.stop_requested()) return;
    const std::int64_t first = part * kRecordsPerPart;
    const std::int64_t records = std::min(kRecordsPerPart, triangles - first);
    std::vector<char> buffer(static_cast<std::size_t>(records * kRecord));
    if (file.read(kHeader + (first * kRecord), buffer) < records * kRecord) {
      isCut = true;
      return;
    }
    MeshMeasure measure;
    MeshVertex* into = memory.get() + (first * 3);
    for (std::int64_t i = 0; i < records; ++i, into += 3) {
      std::array<float, 9> numbers{};
      std::memcpy(numbers.data(), buffer.data() + (i * kRecord) + 12, sizeof(numbers));
      const QVector3D a(numbers[0], numbers[1], numbers[2]);
      const QVector3D b(numbers[3], numbers[4], numbers[5]);
      const QVector3D c(numbers[6], numbers[7], numbers[8]);
      if (!write(a, b, c, into, measure)) std::fill_n(into, 3, MeshVertex{});
    }
    measures[static_cast<std::size_t>(part)] = measure;
  });
  if (stop.stop_requested()) return std::unexpected(Error{.kind = Error::Kind::kCancelled, .detail = {}});
  if (isCut)
    return std::unexpected(
        Error{.kind = Error::Kind::kBroken, .detail = u"The file changed while it was read."_s});
  return finish(std::move(memory), count, measures);
}

// Goes through the words of a text.
class Words {
 public:
  explicit Words(std::string_view text) : text_(text) {}

  std::string_view next() {
    const std::size_t from = text_.find_first_not_of(kSpace);
    if (from == std::string_view::npos) return {};
    const std::size_t to = std::min(text_.find_first_of(kSpace, from), text_.size());
    const std::string_view word = text_.substr(from, to - from);
    text_.remove_prefix(to);
    return word;
  }

  bool skip(std::string_view expected) { return next() == expected; }

  bool read(float& number) {
    std::string_view word = next();
    if (word.starts_with('+')) word.remove_prefix(1);
    const auto [end, problem] = std::from_chars(word.data(), word.data() + word.size(), number);
    return problem == std::errc() && end == word.data() + word.size();
  }

  bool read(QVector3D& point) { return read(point[0]) && read(point[1]) && read(point[2]); }

 private:
  static constexpr std::string_view kSpace = " \t\r\n\f\v";

  std::string_view text_;
};

// The triangles that begin in the first `length` characters: "outer loop vertex x y z vertex x y z vertex x y
// z".
std::vector<MeshVertex> readFacets(std::string_view text, std::size_t length, MeshMeasure& measure) {
  std::vector<MeshVertex> vertices;
  constexpr std::string_view kStart = "outer";
  for (std::size_t at = text.find(kStart); at < length; at = text.find(kStart, at + kStart.size())) {
    Words words(text.substr(at + kStart.size(), kLongestFacet));
    std::array<QVector3D, 3> corners;
    if (!words.skip("loop")) continue;
    if (!std::ranges::all_of(corners,
                             [&](QVector3D& corner) { return words.skip("vertex") && words.read(corner); }))
      continue;
    std::array<MeshVertex, 3> triangle;
    if (write(corners[0], corners[1], corners[2], triangle.data(), measure))
      vertices.insert(vertices.end(), triangle.begin(), triangle.end());
  }
  return vertices;
}

Result<Mesh> readText(const File& file, const std::stop_token& stop) {
  const auto parts = static_cast<int>((file.size() + kTextPerPart - 1) / kTextPerPart);
  std::vector<std::vector<MeshVertex>> found(static_cast<std::size_t>(parts));
  std::vector<MeshMeasure> measures(static_cast<std::size_t>(parts));
  inParallel(parts, threadCount(), [&](int part) {
    if (stop.stop_requested()) return;
    std::string text(static_cast<std::size_t>(kTextPerPart + kLongestFacet), '\0');
    text.resize(static_cast<std::size_t>(file.read(part * kTextPerPart, text)));
    std::ranges::transform(text, text.begin(), [](char each) {
      return each >= 'A' && each <= 'Z' ? static_cast<char>(each + 32) : each;
    });
    const std::size_t length = std::min(text.size(), static_cast<std::size_t>(kTextPerPart));
    const auto index = static_cast<std::size_t>(part);
    found[index] = readFacets(text, length, measures[index]);
  });
  if (stop.stop_requested()) return std::unexpected(Error{.kind = Error::Kind::kCancelled, .detail = {}});

  std::size_t count = 0;
  for (const auto& each : found)
    count += each.size();
  auto memory = std::make_shared_for_overwrite<MeshVertex[]>(count);
  MeshVertex* into = memory.get();
  for (const auto& each : found)
    into = std::ranges::copy(each, into).out;
  return finish(std::move(memory), count, measures);
}

}  // namespace

Result<Mesh> readStl(const QByteArray& path, const std::stop_token& stop) {
  const File file(path);
  if (!file.isOpen()) return std::unexpected(Error::fromErrno(errno));
  std::array<char, 1024> head{};
  const auto known = static_cast<std::size_t>(file.read(0, head));
  std::uint32_t said = 0;
  std::memcpy(&said, head.data() + 80, sizeof(said));

  // Binary files may begin with "solid" as well, so their size decides.
  const std::int64_t room = std::max<std::int64_t>(0, (file.size() - kHeader) / kRecord);
  const bool isExact = file.size() == kHeader + (said * kRecord);
  const std::string_view start(head.data(), known);
  const bool isText = !isExact && start.find('\0') == std::string_view::npos;
  const std::int64_t triangles = std::min<std::int64_t>(said, room);
  if (!isText && triangles == 0)
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = u"There are no triangles in it."_s});

  Result<Mesh> mesh = isText ? readText(file, stop) : readBinary(file, triangles, stop);
  if (mesh && mesh->bounds.isEmpty())
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = u"There are no triangles in it."_s});
  return mesh;
}

}  // namespace peek
