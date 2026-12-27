#include "viewers/office/OfficeConverter.hpp"

#include <sys/resource.h>
#include <csignal>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QUrl>
#include <chrono>
#include <cstdio>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;
using std::chrono_literals::operator""s;

constexpr auto kPatience = 60s;
constexpr int kNiceForPreload = 10;
constexpr int kNoSuchProgram = 127;

const QString kName = u"document"_s;

// Without a network, so that a document cannot tell anyone that it was looked at. Where the system does not
// allow that, with one.
const QString kScript =
    u"command -v soffice >/dev/null || exit 127; "
    "if unshare -rn unshare -V >/dev/null 2>&1; then exec unshare -rn \"$@\"; fi; exec \"$@\""_s;

}  // namespace

std::shared_ptr<OfficeConverter> OfficeConverter::shared(JobPool& jobs) {
  static std::weak_ptr<OfficeConverter> known;
  std::shared_ptr<OfficeConverter> converter = known.lock();
  if (!converter) {
    converter = std::make_shared<OfficeConverter>(jobs);
    known = converter;
  }
  return converter;
}

OfficeConverter::OfficeConverter(JobPool& jobs) : jobs_(jobs) {
  patience_.setSingleShot(true);
  patience_.setInterval(kPatience);
  connect(&patience_, &QTimer::timeout, this, [this] {
    isTooSlow_ = true;
    kill();
  });
  // Nobody may be left to wait for the process when the program ends.
  connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
    job_.cancel();
    if (process_) {
      disconnect(process_.get(), nullptr, this, nullptr);
      kill();
      process_->waitForFinished(1000);
      process_ = nullptr;
    }
    const auto last = std::move(self_);
  });
}

OfficeConverter::~OfficeConverter() = default;

void OfficeConverter::convert(const Request& request) {
  if (running_ && running_->output == request.output && !isDropped_) return;
  if (!running_) {
    begin(request);
    return;
  }
  if (next_ && next_->output != request.output) Q_EMIT dropped(next_->output);
  next_ = request;
  if (!request.isPreload) kill();
}

void OfficeConverter::hurry(const QString& output) {
  if (!next_ || next_->output != output) return;
  next_->isPreload = false;
  isDropped_ = true;
  kill();
}

void OfficeConverter::begin(const Request& request) {
  self_ = shared(jobs_);
  running_ = request;
  isDropped_ = false;
  isTooSlow_ = false;
  // A copy, because LibreOffice puts a lock file next to what it opens, and the name may be anything.
  job_ = jobs_.run(
      request.isPreload ? JobPriority::kPreload : JobPriority::kInteractive, this,
      [from = QFile::decodeName(request.path), folder = folder(),
       name = QString(kName + u'.' + request.suffix), profile = request.profile](const std::stop_token&) {
        QDir(folder).removeRecursively();
        return QDir().mkpath(profile) && QDir().mkpath(folder) && QFile::copy(from, folder + u'/' + name);
      },
      [this](bool isCopied) {
        if (isCopied && !isDropped_) {
          run();
        } else {
          finish(Error{.kind = Error::Kind::kInternal, .detail = u"The file could not be copied."_s});
        }
      });
}

void OfficeConverter::run() {
  process_ = std::make_unique<QProcess>();
  process_->setStandardInputFile(QProcess::nullDevice());
  process_->setStandardOutputFile(QProcess::nullDevice());
  process_->setStandardErrorFile(QProcess::nullDevice());
  // A group of its own, because it starts others.
  process_->setUnixProcessParameters(QProcess::UnixProcessFlag::CreateNewSession);
  if (running_->isPreload)
    process_->setChildProcessModifier([] { ::setpriority(PRIO_PROCESS, 0, kNiceForPreload); });
  connect(process_.get(), &QProcess::finished, this, &OfficeConverter::end);
  connect(process_.get(), &QProcess::errorOccurred, this, [this](QProcess::ProcessError problem) {
    if (problem == QProcess::FailedToStart) end();
  });
  patience_.start();
  process_->start(
      u"/bin/sh"_s,
      {u"-c"_s, kScript, u"sh"_s, u"soffice"_s,
       u"-env:UserInstallation="_s + QUrl::fromLocalFile(running_->profile).toString(QUrl::FullyEncoded),
       u"--headless"_s, u"--norestore"_s, u"--convert-to"_s, running_->format, u"--outdir"_s,
       folder() + u"/out"_s, folder() + u'/' + kName + u'.' + running_->suffix});
}

void OfficeConverter::kill() {
  if (running_ && !isTooSlow_) isDropped_ = true;
  if (process_ && process_->processId() > 0) ::kill(-static_cast<pid_t>(process_->processId()), SIGKILL);
}

void OfficeConverter::end() {
  patience_.stop();
  const bool isMissing =
      process_->error() == QProcess::FailedToStart || process_->exitCode() == kNoSuchProgram;
  process_.release()->deleteLater();
  job_ = jobs_.run(
      JobPriority::kInteractive, this,
      [folder = folder(), output = running_->output, format = running_->format](const std::stop_token&) {
        const QString result = folder + u"/out/"_s + kName + u'.' + format;
        const bool isThere =
            std::rename(QFile::encodeName(result).constData(), QFile::encodeName(output).constData()) == 0;
        QDir(folder).removeRecursively();
        return isThere;
      },
      [this, isMissing](bool isThere) {
        if (isThere) {
          finish(std::nullopt);
        } else if (isMissing) {
          finish(Error{.kind = Error::Kind::kUnsupported, .detail = u"LibreOffice is not installed."_s});
        } else if (isTooSlow_) {
          finish(Error{.kind = Error::Kind::kTooLarge,
                       .detail = u"LibreOffice was not done with it after a minute."_s});
        } else {
          finish(Error{.kind = Error::Kind::kBroken, .detail = u"LibreOffice could not read it."_s});
        }
      });
}

void OfficeConverter::finish(const std::optional<Error>& error) {
  const auto self = std::move(self_);  // may be the last one
  const QString output = running_->output;
  const bool wasDropped = std::exchange(isDropped_, false) && error;
  running_.reset();
  if (next_) {
    const Request next = *std::exchange(next_, std::nullopt);
    begin(next);
  }
  if (wasDropped)
    Q_EMIT dropped(output);
  else
    Q_EMIT finished(output, error);
}

}  // namespace peek
