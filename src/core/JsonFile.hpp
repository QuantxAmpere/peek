#pragma once

#include <QFileSystemWatcher>
#include <QJsonObject>
#include <QObject>
#include <QTimer>

#include "core/JobPool.hpp"

namespace peek {

// A small JSON file with one object that stays in memory. Reads and writes happen in jobs, except for the
// first read, which has to be there before anything else starts. Keys that nobody knows survive.
class JsonFile : public QObject {
  Q_OBJECT

 public:
  JsonFile(JobPool& jobs, QString path, QObject* parent = nullptr);
  ~JsonFile() override;  // writes what has not been written yet
  Q_DISABLE_COPY_MOVE(JsonFile)

  QJsonValue value(const QString& key) const { return values_.value(key); }

  void setValue(const QString& key, const QJsonValue& value);
  void remove(const QString& key);

  const QJsonObject& values() const { return values_; }

  // Also picks up changes that others make to the file, from now on.
  void watch();

 Q_SIGNALS:
  void changedOutside();

 private:
  void save();
  void reload();

  JobPool& jobs_;
  QString path_;
  QJsonObject values_;
  QTimer saveTimer_;
  QTimer reloadTimer_;
  QFileSystemWatcher* watcher_ = nullptr;
  Job saving_;
  Job reading_;
  bool isSaving_ = false;
};

}  // namespace peek
