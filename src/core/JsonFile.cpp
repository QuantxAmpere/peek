#include "core/JsonFile.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <chrono>

namespace peek {
namespace {

QJsonObject readObject(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) return {};
  return QJsonDocument::fromJson(file.readAll()).object();  // empty if it is broken
}

bool writeObject(const QString& path, const QJsonObject& object) {
  QDir().mkpath(QFileInfo(path).path());
  QSaveFile file(path);
  // A settings file that is a symlink into someone's dotfiles stays one: QSaveFile writes to its target.
  return file.open(QIODevice::WriteOnly) && file.write(QJsonDocument(object).toJson()) >= 0 && file.commit();
}

}  // namespace

JsonFile::JsonFile(JobPool& jobs, QString path, QObject* parent)
    : QObject(parent), jobs_(jobs), path_(std::move(path)), values_(readObject(path_)) {
  using std::chrono_literals::operator""ms;
  saveTimer_.setSingleShot(true);
  saveTimer_.setInterval(50ms);
  connect(&saveTimer_, &QTimer::timeout, this, &JsonFile::save);
  reloadTimer_.setSingleShot(true);
  reloadTimer_.setInterval(50ms);
  connect(&reloadTimer_, &QTimer::timeout, this, &JsonFile::reload);
}

JsonFile::~JsonFile() {
  if (saveTimer_.isActive() || isSaving_) writeObject(path_, values_);
}

void JsonFile::setValue(const QString& key, const QJsonValue& value) {
  if (values_.value(key) == value) return;
  values_.insert(key, value);
  saveTimer_.start();
}

void JsonFile::remove(const QString& key) {
  if (!values_.contains(key)) return;
  values_.remove(key);
  saveTimer_.start();
}

void JsonFile::watch() {
  if (watcher_ != nullptr) return;
  // The folder, because most programs replace a file instead of writing into it.
  const QString folder = QFileInfo(path_).path();
  QDir().mkpath(folder);
  watcher_ = new QFileSystemWatcher({folder}, this);
  if (QFile::exists(path_)) watcher_->addPath(path_);
  const auto later = [this] { reloadTimer_.start(); };
  connect(watcher_, &QFileSystemWatcher::directoryChanged, this, later);
  connect(watcher_, &QFileSystemWatcher::fileChanged, this, later);
}

void JsonFile::save() {
  if (isSaving_) {
    saveTimer_.start();  // one after the other, so that the newest wins
    return;
  }
  isSaving_ = true;
  saving_ = jobs_.run(
      JobPriority::kInteractive, this,
      [path = path_, values = values_](const std::stop_token&) { return writeObject(path, values); },
      [this](bool) { isSaving_ = false; });
}

void JsonFile::reload() {
  if (saveTimer_.isActive() || isSaving_) {
    reloadTimer_.start();
    return;
  }
  reading_ = jobs_.run(
      JobPriority::kInteractive, this, [path = path_](const std::stop_token&) { return readObject(path); },
      [this](const QJsonObject& values) {
        if (!watcher_->files().contains(path_)) watcher_->addPath(path_);
        if (values == values_ || saveTimer_.isActive()) return;
        values_ = values;
        Q_EMIT changedOutside();
      });
}

}  // namespace peek
