#include "viewers/folder/FolderRows.hpp"

#include <QFile>

#include "core/Format.hpp"

namespace peek {

using Qt::StringLiterals::operator""_s;

void FolderRows::setEntries(FolderEntries entries) {
  entries_ = std::move(entries);
  sizes_.clear();
  Q_EMIT reset();
  Q_EMIT countChanged();
}

void FolderRows::setSizes(std::vector<qint64> sizes) {
  sizes_ = std::move(sizes);
  Q_EMIT rowsChanged(0, static_cast<qint64>(sizes_.size()));
}

qint64 FolderRows::count() const {
  const auto shown = static_cast<qint64>(entries_.shown.size());
  return shown + (entries_.count > shown ? 1 : 0);
}

std::vector<EntryRows::Column> FolderRows::columns() const {
  return {{.title = u"Size"_s, .width = 90}, {.title = u"Changed"_s, .width = 160}};
}

EntryRows::Entry FolderRows::entry(qint64 row) const {
  const auto index = static_cast<std::size_t>(row);
  if (index >= entries_.shown.size()) {
    const auto left = static_cast<std::uint64_t>(entries_.count) - entries_.shown.size();
    return {.name = u"and %1 more"_s.arg(formatCount(left)), .note = {}, .cells = {}, .isDim = true};
  }
  const FolderEntry& entry = entries_.shown[index];
  QString size;
  if (!entry.isFolder)
    size = formatSize(static_cast<std::uint64_t>(entry.size));
  else if (index < sizes_.size())
    size = formatSize(static_cast<std::uint64_t>(sizes_[index]));
  return {.name = QFile::decodeName(entry.name),
          .note = entry.isLink ? u"link"_s : QString(),
          .cells = {size, entry.modified == 0 ? QString() : formatTime(entry.modified)},
          .isFolder = entry.isFolder,
          .isDim = entry.name.startsWith('.')};
}

}  // namespace peek
