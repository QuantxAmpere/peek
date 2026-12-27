#include "viewers/gcode/GcodeFile.hpp"

#include <archive.h>
#include <archive_entry.h>
#include <QFile>
#include <memory>

#include "core/NaturalOrder.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr qint64 kMostBytes = qint64{3} << 30;
constexpr qint64 kStep = qint64{4} << 20;

struct CloseArchive {
  void operator()(archive* reader) const { archive_read_free(reader); }
};

Error cancelled() {
  return {.kind = Error::Kind::kCancelled, .detail = {}};
}

Error tooLarge() {
  return {.kind = Error::Kind::kTooLarge, .detail = u"It is larger than 3 GB."_s};
}

// Not mapped, because a slicer that writes the file again would crash this program.
Result<QByteArray> readPlain(const QByteArray& path, const std::stop_token& stop) {
  QFile file(QFile::decodeName(path));
  if (!file.open(QIODevice::ReadOnly | QIODevice::Unbuffered))
    return std::unexpected(Error{.kind = Error::Kind::kNoPermission, .detail = file.errorString()});
  if (file.size() > kMostBytes) return std::unexpected(tooLarge());
  QByteArray text(file.size(), Qt::Uninitialized);
  qint64 done = 0;
  while (done < text.size()) {
    if (stop.stop_requested()) return std::unexpected(cancelled());
    const qint64 count = file.read(text.data() + done, std::min(kStep, text.size() - done));
    if (count <= 0) break;
    done += count;
  }
  text.truncate(done);
  return text;
}

using Reader = std::unique_ptr<archive, CloseArchive>;

Reader openZip(const QByteArray& path) {
  Reader reader(archive_read_new());
  archive_read_support_format_zip(reader.get());
  if (archive_read_open_filename(reader.get(), path.constData(), 1 << 20) != ARCHIVE_OK) return nullptr;
  return reader;
}

Result<QByteArray> unpack(archive* reader, const std::stop_token& stop) {
  QByteArray text;
  const void* data = nullptr;
  std::size_t size = 0;
  la_int64_t offset = 0;
  while (archive_read_data_block(reader, &data, &size, &offset) == ARCHIVE_OK) {
    if (stop.stop_requested()) return std::unexpected(cancelled());
    if (text.size() + static_cast<qint64>(size) > kMostBytes) return std::unexpected(tooLarge());
    text.append(static_cast<const char*>(data), static_cast<qsizetype>(size));
  }
  return text;
}

}  // namespace

Result<GcodeFile> GcodeFile::read(const QByteArray& path, const QString& plate, const std::stop_token& stop) {
  GcodeFile file;
  {
    QFile probe(QFile::decodeName(path));
    if (!probe.open(QIODevice::ReadOnly))
      return std::unexpected(Error{.kind = Error::Kind::kNoPermission, .detail = probe.errorString()});
    if (probe.peek(4) != "PK\x03\x04") {
      Result<QByteArray> text = readPlain(path, stop);
      if (!text) return std::unexpected(text.error());
      file.text = *std::move(text);
      return file;
    }
  }

  const Reader list = openZip(path);
  const Error broken{.kind = Error::Kind::kBroken, .detail = u"The file cannot be unpacked."_s};
  if (!list) return std::unexpected(broken);
  archive_entry* entry = nullptr;
  while (archive_read_next_header(list.get(), &entry) >= ARCHIVE_WARN) {
    const QString name = QString::fromUtf8(archive_entry_pathname(entry));
    if (name.endsWith(u".gcode"_s)) file.plates.append(name);
  }
  std::ranges::sort(file.plates,
                    [](const QString& a, const QString& b) { return comesBefore(a.toUtf8(), b.toUtf8()); });
  if (file.plates.isEmpty())
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = u"There is no G-code in it."_s});
  file.plate = file.plates.contains(plate) ? plate : file.plates.first();

  const Reader reader = openZip(path);
  while (reader && archive_read_next_header(reader.get(), &entry) >= ARCHIVE_WARN) {
    if (QString::fromUtf8(archive_entry_pathname(entry)) != file.plate) continue;
    Result<QByteArray> text = unpack(reader.get(), stop);
    if (!text) return std::unexpected(text.error());
    file.text = *std::move(text);
    return file;
  }
  return std::unexpected(broken);
}

}  // namespace peek
