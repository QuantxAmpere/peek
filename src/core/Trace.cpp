#include "core/Trace.hpp"

#include <QFile>
#include <QJsonDocument>
#include <chrono>
#include <memory>
#include <mutex>

namespace peek {

std::int64_t monotonicNs() {
  // steady_clock is CLOCK_MONOTONIC in libstdc++.
  return std::chrono::steady_clock::now().time_since_epoch().count();
}

namespace trace {
namespace {

class Sink {
 public:
  Sink() {
    const QString path = qEnvironmentVariable("PEEK_TRACE");
    if (path.isEmpty()) return;
    auto file = std::make_unique<QFile>(path);
    if (file->open(QIODevice::WriteOnly | QIODevice::Append)) file_ = std::move(file);
  }

  bool open() const { return file_ != nullptr; }

  void write(const QJsonObject& object) {
    const QByteArray line = QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
    const std::scoped_lock lock(mutex_);
    file_->write(line);
    file_->flush();
  }

 private:
  std::mutex mutex_;
  std::unique_ptr<QFile> file_;
};

Sink& sink() {
  static Sink instance;
  return instance;
}

}  // namespace

bool enabled() {
  static const bool kEnabled = sink().open();
  return kEnabled;
}

void event(QByteArrayView name, const QJsonObject& fields) {
  if (enabled()) eventAt(name, monotonicNs(), fields);
}

void eventAt(QByteArrayView name, std::int64_t timeNs, const QJsonObject& fields) {
  if (!enabled()) return;
  QJsonObject object = fields;
  object.insert(QLatin1StringView("event"), QString::fromLatin1(name));
  object.insert(QLatin1StringView("time"), qint64{timeNs});
  sink().write(object);
}

}  // namespace trace
}  // namespace peek
