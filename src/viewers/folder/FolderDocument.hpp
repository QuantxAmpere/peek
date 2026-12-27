#pragma once

#include <QVariantList>

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/folder/FolderCounter.hpp"
#include "viewers/folder/FolderRows.hpp"

namespace peek {

// A folder: what is known about it, what is in it, and how much everything below it takes.
class FolderDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(QVariantList details READ details NOTIFY loaded)  // {label, value}
  Q_PROPERTY(peek::FolderRows* rows READ rows CONSTANT)
  Q_PROPERTY(bool counting READ isCounting NOTIFY counted)
  Q_PROPERTY(QString files READ files NOTIFY counted)
  Q_PROPERTY(QString folders READ folders NOTIFY counted)
  Q_PROPERTY(QString size READ size NOTIFY counted)
  Q_PROPERTY(QString onDisk READ onDisk NOTIFY counted)
  Q_PROPERTY(QString leftOut READ leftOut NOTIFY counted)
  Q_PROPERTY(QVariantList kinds READ kinds NOTIFY counted)      // {name, share, size}, the largest first
  Q_PROPERTY(QVariantList largest READ largest NOTIFY counted)  // the same for direct entries

 public:
  static const ViewerType kType;

  FolderDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;
  void deactivate() override;
  qint64 memoryCost() const override;

  QVariantList details() const { return details_; }

  FolderRows* rows() { return &rows_; }

  bool isCounting() const { return !count_.isDone; }

  QString files() const;
  QString folders() const;
  QString size() const;
  QString onDisk() const;
  QString leftOut() const;
  QVariantList kinds() const;
  QVariantList largest() const;

 Q_SIGNALS:
  void loaded();
  void counted();

 private:
  void count();

  JobPool& jobs_;
  FolderRows rows_;
  QVariantList details_;
  FolderCount count_;
  bool isActive_ = false;
  bool hasEntries_ = false;
  Job describing_;
  Job reading_;
  Job counting_;
};

}  // namespace peek
