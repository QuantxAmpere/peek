#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QString>
#include <optional>

#include "core/Error.hpp"

namespace peek {

// Has a file converted by peek-worker, a process of its own: the libraries for some formats crash or hang on
// bad files. Destroying it stops the work.
class WorkerProcess : public QObject {
  Q_OBJECT

 public:
  using QObject::QObject;
  ~WorkerProcess() override;
  Q_DISABLE_COPY_MOVE(WorkerProcess)

  // `job` is "mesh", for example. The result goes into the file `output`.
  void start(const QString& job, const QByteArray& uri, const QString& output);

 Q_SIGNALS:
  void message(const QJsonObject& message);  // one line of its output
  void finished(const std::optional<peek::Error>& error);

 private:
  void readMessages();
  void end(int code, QProcess::ExitStatus status);

  QProcess* process_ = nullptr;
  std::optional<Error> error_;
  bool isDone_ = false;
};

}  // namespace peek
