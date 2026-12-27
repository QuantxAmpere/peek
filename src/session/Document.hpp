#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <optional>

#include "core/Error.hpp"
#include "core/FileInfo.hpp"
#include "core/JobPool.hpp"

namespace peek {

// One opened file: loads in the background and holds the data that a viewer shows. Knows nothing about QML
// items or the GPU, so that preloading touches neither.
class Document : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(Stage stage READ stage NOTIFY stageChanged)
  Q_PROPERTY(bool loading READ isLoading NOTIFY stageChanged)
  Q_PROPERTY(bool ready READ isReady NOTIFY stageChanged)
  Q_PROPERTY(QString name READ name CONSTANT)
  Q_PROPERTY(QString mimeType READ mimeType CONSTANT)
  Q_PROPERTY(QString facts READ facts NOTIFY factsChanged)
  Q_PROPERTY(bool unsaved READ isUnsaved NOTIFY unsavedChanged)  // changed, but not in the file
  Q_PROPERTY(QString errorText READ errorText NOTIFY errorChanged)
  Q_PROPERTY(QString errorDetail READ errorDetail NOTIFY errorChanged)

 public:
  enum class Stage : std::uint8_t {
    kLoading,  // nothing to show yet; the viewer shows its outline or loading animation
    kPartial,  // something real is there: a thumbnail, the first pages, the first rows
    kReady,    // everything that the first screen needs is there
    kFailed,   // error() says why
  };
  Q_ENUM(Stage)

  explicit Document(FileInfo info) : info_(std::move(info)) {}

  // Starts loading. Called once, on the GUI thread; must return in under 1 ms.
  virtual void load(JobPriority priority) = 0;
  // A preload turns into the real thing: raises the priority of the running jobs and starts what preloading
  // left out.
  virtual void activate() = 0;

  // Not visible any more: stop playback, drop what is quick to get back.
  virtual void deactivate() {}

  virtual qint64 memoryCost() const = 0;

  // It must not be forgotten now, because it is writing something.
  virtual bool isBusy() const { return false; }

  const FileInfo& info() const { return info_; }

  Stage stage() const { return stage_; }

  bool isLoading() const { return stage_ == Stage::kLoading; }

  bool isReady() const { return stage_ == Stage::kReady; }

  const std::optional<Error>& error() const { return error_; }

  QString name() const { return info_.name(); }

  QString mimeType() const { return info_.mime.name(); }

  QString facts() const { return facts_; }

  bool isUnsaved() const { return isUnsaved_; }

  QString errorText() const;

  QString errorDetail() const { return error_ ? error_->detail : QString(); }

  // Shows the document as a stand-in for one that could not be opened, with the reason on top.
  void explain(const Error& error);

 Q_SIGNALS:
  void stageChanged();
  void factsChanged();
  void errorChanged();
  void unsavedChanged();
  // What was changed is in this file now. `text` says so.
  void saved(const QByteArray& uri, const QString& text);

 protected:
  void setStage(Stage stage);
  void setFacts(const QString& facts);
  void setUnsaved(bool isUnsaved);
  void fail(const Error& error);

 private:
  FileInfo info_;
  Stage stage_ = Stage::kLoading;
  std::optional<Error> error_;
  QString facts_;
  bool isUnsaved_ = false;
};

}  // namespace peek
