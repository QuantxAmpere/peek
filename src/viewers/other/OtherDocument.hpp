#pragma once

#include <QVariantList>

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/other/HexRows.hpp"

namespace peek {

// Any file at all: what the file system knows about it, and its bytes.
class OtherDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(QString kind READ kind NOTIFY loaded)
  Q_PROPERTY(QVariantList details READ details NOTIFY loaded)  // {label, value}
  Q_PROPERTY(QString note READ note NOTIFY loaded)
  Q_PROPERTY(QString program READ program NOTIFY programChanged)
  Q_PROPERTY(peek::HexRows* bytes READ bytes CONSTANT)

 public:
  static const ViewerType kType;

  OtherDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;

  qint64 memoryCost() const override { return bytes_.memoryCost(); }

  QString kind() const;

  QVariantList details() const { return details_; }

  QString note() const;

  QString program() const { return program_; }  // the one that Return opens it with

  HexRows* bytes() { return &bytes_; }

 Q_SIGNALS:
  void loaded();
  void programChanged();

 private:
  JobPool& jobs_;
  Job reading_;
  Job asking_;
  HexRows bytes_;
  QVariantList details_;
  QString program_;
};

}  // namespace peek
