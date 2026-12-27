#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QTimer>
#include <memory>
#include <optional>

#include "core/Error.hpp"
#include "core/JobPool.hpp"

namespace peek {

// Lets LibreOffice convert files, one after the other. All documents share one, and it finishes what it has
// begun even when nobody looks at the document any more: it is worth keeping. Only a file that somebody waits
// for gets in between.
class OfficeConverter : public QObject {
  Q_OBJECT

 public:
  struct Request {
    QByteArray path;
    QString suffix;   // of the file, which tells LibreOffice what it is
    QString format;   // that it should become
    QString output;   // where the result belongs
    QString profile;  // LibreOffice's own settings, apart from the user's
    bool isPreload = false;
  };

  // The one that is there already, if there is one.
  static std::shared_ptr<OfficeConverter> shared(JobPool& jobs);

  explicit OfficeConverter(JobPool& jobs);
  ~OfficeConverter() override;
  Q_DISABLE_COPY_MOVE(OfficeConverter)

  // Replaces a request that has not begun yet.
  void convert(const Request& request);
  // Somebody is waiting for this one now.
  void hurry(const QString& output);

 Q_SIGNALS:
  void finished(const QString& output, const std::optional<peek::Error>& error);
  // Something else was more important. Ask again if it is still needed.
  void dropped(const QString& output);

 private:
  void begin(const Request& request);
  void run();
  void end();
  void kill();
  void finish(const std::optional<Error>& error);

  QString folder() const { return running_->output + u".part"; }

  JobPool& jobs_;
  std::optional<Request> running_;
  std::optional<Request> next_;
  std::shared_ptr<OfficeConverter> self_;  // while something is running
  std::unique_ptr<QProcess> process_;
  Job job_;  // before and after the process
  QTimer patience_;
  bool isDropped_ = false;
  bool isTooSlow_ = false;
};

}  // namespace peek
