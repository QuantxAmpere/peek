#pragma once

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/archive/ArchiveReader.hpp"
#include "viewers/archive/ArchiveRows.hpp"

namespace peek {

// What is in an archive. Nothing is ever written to the disk.
class ArchiveDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(peek::ArchiveRows* rows READ rows CONSTANT)
  Q_PROPERTY(double progress READ progress NOTIFY listed)
  Q_PROPERTY(bool reading READ isReading NOTIFY listed)
  Q_PROPERTY(QString note READ note NOTIFY listed)  // why something is missing
  Q_PROPERTY(QString noteDetail READ noteDetail NOTIFY listed)

 public:
  static const ViewerType kType;

  ArchiveDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;
  void deactivate() override;
  qint64 memoryCost() const override;

  ArchiveRows* rows() { return &rows_; }

  double progress() const { return listing_.progress; }

  bool isReading() const { return !listing_.isDone; }

  QString note() const;

  QString noteDetail() const { return listing_.damage ? listing_.damage->detail : QString(); }

 Q_SIGNALS:
  void listed();

 private:
  void read(JobPriority priority, qint64 most);
  void take(Result<ArchiveListing> listing);

  JobPool& jobs_;
  ArchiveRows rows_;
  ArchiveListing listing_;
  bool isAtLimit_ = false;  // it was stopped before the end
  bool isActive_ = false;
  Job reading_;
};

}  // namespace peek
