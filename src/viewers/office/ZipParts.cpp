#include "viewers/office/ZipParts.hpp"

#include <archive.h>
#include <archive_entry.h>
#include <QDir>
#include <QFile>
#include <QUrl>
#include <QXmlStreamReader>
#include <memory>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr qint64 kMostBytes = qint64{512} * 1024 * 1024;  // unpacked

struct CloseArchive {
  void operator()(archive* reader) const { archive_read_free(reader); }
};

}  // namespace

Result<ZipParts> ZipParts::read(const QByteArray& path, const Wanted& wanted, const std::stop_token& stop,
                                qint64 mostOfEach) {
  const std::unique_ptr<archive, CloseArchive> reader(archive_read_new());
  archive_read_support_format_zip(reader.get());
  const auto broken = [&reader] {
    return std::unexpected(
        Error{.kind = Error::Kind::kBroken, .detail = QString::fromUtf8(archive_error_string(reader.get()))});
  };
  // Only what is warmed up with is in the program itself, and small.
  QByteArray resource;
  if (path.startsWith(':')) {
    QFile file(QFile::decodeName(path));
    if (file.open(QIODevice::ReadOnly)) resource = file.readAll();
  }
  const int opened = path.startsWith(':')
                         ? archive_read_open_memory(reader.get(), resource.constData(),
                                                    static_cast<std::size_t>(resource.size()))
                         : archive_read_open_filename(reader.get(), path.constData(), 1 << 16);
  if (opened != ARCHIVE_OK) return broken();
  ZipParts result;
  qint64 all = 0;
  archive_entry* entry = nullptr;
  int state = ARCHIVE_OK;
  while ((state = archive_read_next_header(reader.get(), &entry)) == ARCHIVE_OK || state == ARCHIVE_WARN) {
    if (stop.stop_requested()) return std::unexpected(Error{.kind = Error::Kind::kCancelled, .detail = {}});
    const QByteArray name = archive_entry_pathname(entry);
    if (!wanted(name)) continue;
    QByteArray content;
    if (archive_entry_size_is_set(entry) != 0)
      content.reserve(
          static_cast<qsizetype>(std::min<qint64>({archive_entry_size(entry), mostOfEach, kMostBytes})));
    const void* data = nullptr;
    std::size_t size = 0;
    la_int64_t offset = 0;
    while (content.size() < mostOfEach &&
           archive_read_data_block(reader.get(), &data, &size, &offset) == ARCHIVE_OK) {
      all += static_cast<qint64>(size);
      if (all > kMostBytes || stop.stop_requested())
        return std::unexpected(Error{.kind = Error::Kind::kTooLarge, .detail = {}});
      content.append(static_cast<const char*>(data), static_cast<qsizetype>(size));
    }
    result.parts_.insert(name, std::move(content));
  }
  if (state != ARCHIVE_EOF && result.parts_.isEmpty()) return broken();
  return result;
}

QByteArray ZipParts::relationsOf(const QByteArray& part) {
  const qsizetype name = part.lastIndexOf('/') + 1;
  return part.first(name) + "_rels/" + part.mid(name) + ".rels";
}

QHash<QString, QByteArray> ZipParts::relations(const QByteArray& part) const {
  QHash<QString, QByteArray> targets;
  const QString folder = QString::fromUtf8(part.first(std::max<qsizetype>(0, part.lastIndexOf('/'))));
  QXmlStreamReader xml(find(relationsOf(part)));
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement || xml.name() != "Relationship"_L1) continue;
    const QXmlStreamAttributes attributes = xml.attributes();
    if (attributes.value("TargetMode"_L1) == "External"_L1) continue;
    const QString target = QUrl::fromPercentEncoding(attributes.value("Target"_L1).toUtf8());
    const QString name = target.startsWith(u'/') ? target.mid(1) : QDir::cleanPath(folder + u'/' + target);
    targets.insert(attributes.value("Id"_L1).toString(), name.toUtf8());
  }
  return targets;
}

}  // namespace peek
