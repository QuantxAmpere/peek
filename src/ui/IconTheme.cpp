#include "ui/IconTheme.hpp"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QImageReader>
#include <QStandardPaths>
#include <algorithm>
#include <climits>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

using Section = QHash<QString, QString>;

QHash<QString, Section> readIndex(const QString& path) {
  QHash<QString, Section> sections;
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return sections;
  QString current;
  for (const QByteArray& bytes : file.readAll().split('\n')) {
    const QString line = QString::fromUtf8(bytes).trimmed();
    if (line.startsWith(u'[') && line.endsWith(u']')) {
      current = line.sliced(1, line.size() - 2);
    } else if (const qsizetype equals = line.indexOf(u'='); equals > 0 && !line.startsWith(u'#')) {
      sections[current].insert(line.first(equals).trimmed(), line.sliced(equals + 1).trimmed());
    }
  }
  return sections;
}

int number(const Section& section, const QString& key, int fallback) {
  bool isNumber = false;
  const int value = section.value(key).toInt(&isNumber);
  return isNumber ? value : fallback;
}

}  // namespace

IconTheme::IconTheme(const QString& name, const QStringList& folders) {
  QStringList loaded;
  load(name, folders, loaded);
  load(u"Adwaita"_s, folders, loaded);  // has an icon for every kind of file
  load(u"hicolor"_s, folders, loaded);
}

QStringList IconTheme::systemFolders() {
  QStringList folders = {QDir::homePath() + u"/.icons"_s};
  for (const QString& data : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
    folders.append(data + u"/icons"_s);
  }
  return folders;
}

void IconTheme::load(const QString& name, const QStringList& folders, QStringList& loaded) {
  if (name.isEmpty() || loaded.contains(name)) return;
  loaded.append(name);
  QStringList roots;
  for (const QString& folder : folders) {
    if (QDir(folder + u'/' + name).exists()) roots.append(folder + u'/' + name + u'/');
  }
  QHash<QString, Section> index;
  for (const QString& root : roots) {
    index = readIndex(root + u"index.theme"_s);
    if (!index.isEmpty()) break;
  }
  const Section head = index.value(u"Icon Theme"_s);
  QList<Directory> directories;
  for (const QString& directory : head.value(u"Directories"_s).split(u',', Qt::SkipEmptyParts)) {
    const Section section = index.value(directory.trimmed());
    if (section.value(u"Context"_s) == "Actions"_L1) continue;  // never the icon of a file
    const int size = number(section, u"Size"_s, 48) * number(section, u"Scale"_s, 1);
    const bool scales = section.value(u"Type"_s) == "Scalable"_L1;
    for (const QString& root : roots) {
      directories.append({.path = root + directory.trimmed() + u'/',
                          .smallest = scales ? number(section, u"MinSize"_s, size) : size,
                          .largest = scales ? number(section, u"MaxSize"_s, size) : size});
    }
  }
  themes_.append(directories);
  for (const QString& parent : head.value(u"Inherits"_s).split(u',', Qt::SkipEmptyParts)) {
    if (parent.trimmed() != "hicolor"_L1) load(parent.trimmed(), folders, loaded);
  }
}

std::optional<QString> IconTheme::find(const QStringList& names, int size) const {
  for (const QList<Directory>& theme : themes_) {
    for (const QString& name : names) {
      if (auto path = findIn(theme, name, size)) return path;
    }
  }
  return std::nullopt;
}

std::optional<QString> IconTheme::findIn(const QList<Directory>& theme, const QString& name, int size) {
  std::optional<QString> best;
  int bestDistance = INT_MAX;
  for (const Directory& directory : theme) {
    // Making an icon smaller looks better than making it larger.
    int distance = 0;
    if (size < directory.smallest) distance = directory.smallest - size;
    if (size > directory.largest) distance = (size - directory.largest) * 4;
    if (distance >= bestDistance) continue;
    for (const QLatin1StringView ending : {".svg"_L1, ".png"_L1}) {
      const QString path = directory.path + name + ending;
      if (!QFile::exists(path)) continue;
      best = path;
      bestDistance = distance;
      break;
    }
  }
  return best;
}

QImage IconTheme::render(const QStringList& names, int size) const {
  const auto path = find(names, size);
  if (!path) return {};
  QImageReader reader(*path);
  const QSize natural = reader.size();
  if (natural.isValid()) reader.setScaledSize(natural.scaled(size, size, Qt::KeepAspectRatio));
  return reader.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

}  // namespace peek
