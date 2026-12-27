#include "core/WorkerProcess.hpp"

#include <QCoreApplication>
#include <QJsonDocument>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

}  // namespace

WorkerProcess::~WorkerProcess() {
  if (process_ == nullptr) return;
  disconnect(process_, nullptr, this, nullptr);
  if (process_->state() == QProcess::NotRunning) {
    delete process_;
    return;
  }
  // The destructor of QProcess waits, so it has to come after the end.
  connect(process_, &QProcess::finished, process_, &QObject::deleteLater);
  process_->kill();
}

void WorkerProcess::start(const QString& job, const QByteArray& uri, const QString& output) {
  process_ = new QProcess;
  process_->setProcessChannelMode(QProcess::ForwardedErrorChannel);
  process_->setStandardInputFile(QProcess::nullDevice());
  connect(process_, &QProcess::readyReadStandardOutput, this, &WorkerProcess::readMessages);
  connect(process_, &QProcess::finished, this, &WorkerProcess::end);
  connect(process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError problem) {
    if (problem != QProcess::FailedToStart) return;
    Q_EMIT finished(Error{.kind = Error::Kind::kInternal, .detail = process_->errorString()});
  });
  // A URI, because names of files need not be text.
  process_->start(QCoreApplication::applicationDirPath() + u"/peek-worker"_s,
                  {job, QString::fromLatin1(uri), output}, QIODevice::ReadOnly);
}

void WorkerProcess::readMessages() {
  while (process_->canReadLine()) {
    const QJsonObject line = QJsonDocument::fromJson(process_->readLine()).object();
    if (line.contains("error"_L1)) {
      const bool isTooLarge = line.value("kind"_L1).toString() == "tooLarge"_L1;
      error_ = Error{.kind = isTooLarge ? Error::Kind::kTooLarge : Error::Kind::kBroken,
                     .detail = line.value("error"_L1).toString()};
    }
    if (line.contains("done"_L1)) isDone_ = true;
    Q_EMIT message(line);
  }
}

void WorkerProcess::end(int code, QProcess::ExitStatus status) {
  readMessages();
  if (!error_ && (!isDone_ || code != 0 || status != QProcess::NormalExit)) {
    const QString detail = status == QProcess::NormalExit ? u"The converter gave up."_s
                                                          : u"The converter crashed on this file."_s;
    error_ = Error{.kind = Error::Kind::kBroken, .detail = detail};
  }
  Q_EMIT finished(error_);
}

}  // namespace peek
