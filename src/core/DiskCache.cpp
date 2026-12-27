#include "core/DiskCache.hpp"

#include <fcntl.h>
#include <sys/stat.h>

#include <QCryptographicHash>
#include <QDateTime>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <algorithm>
#include <vector>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;

constexpr qint64 kUnfinishedFor = qint64{60} * 60;  // seconds

}  // namespace

QString DiskCache::path(const QString& kind, const FileInfo& info, int version) const {
  QCryptographicHash hash(QCryptographicHash::Sha256);
  hash.addData(info.uri);
  for (const qint64 number :
       {static_cast<qint64>(info.stat.stx_size), static_cast<qint64>(info.stat.stx_mtime.tv_sec),
        static_cast<qint64>(info.stat.stx_mtime.tv_nsec), static_cast<qint64>(version)}) {
    hash.addData(QByteArrayView("\n"));
    hash.addData(QByteArray::number(number));
  }
  return folder_ + u'/' + kind + u'/' + QString::fromLatin1(hash.result().toHex());
}

bool DiskCache::use(const QString& path) {
  // The time of the last access is not reliable, because most systems do not update it on every read.
  return ::utimensat(AT_FDCWD, QFile::encodeName(path).constData(), nullptr, 0) == 0;
}

std::optional<QByteArray> DiskCache::read(const QString& path) const {
  QFile file(path);
  if (!use(path) || !file.open(QIODevice::ReadOnly) || file.size() > most_) return std::nullopt;
  return file.readAll();
}

bool DiskCache::write(const QString& path, const QByteArray& data) {
  if (!QDir().mkpath(QFileInfo(path).path())) return false;
  QSaveFile file(path);
  return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit();
}

void DiskCache::cleanUp(const std::stop_token& stop) const {
  std::vector<QFileInfo> files;
  qint64 size = 0;
  QDirIterator all(folder_, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
  while (all.hasNext()) {
    if (stop.stop_requested()) return;
    QFileInfo file = all.nextFileInfo();
    if (file.filePath().startsWith(folder_ + u'/' + kOfficeProfile)) continue;
    // The names of results have no dot.
    const bool isUnfinished = file.fileName().contains(".part"_L1) || file.fileName().endsWith(".draft"_L1);
    if (isUnfinished && file.lastModified().secsTo(QDateTime::currentDateTime()) > kUnfinishedFor &&
        QFile::remove(file.filePath()))
      continue;
    size += file.size();
    files.push_back(std::move(file));
  }
  std::ranges::sort(files, {}, [](const QFileInfo& file) { return file.lastModified(); });
  for (const QFileInfo& file : files) {
    if (size <= most_ || stop.stop_requested()) return;
    if (QFile::remove(file.filePath())) size -= file.size();
  }
}

}  // namespace peek
