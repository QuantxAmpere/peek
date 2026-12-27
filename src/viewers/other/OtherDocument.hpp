#pragma once

#include <QVariantList>

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/other/HexDump.hpp"

namespace peek {

// Any file at all: what the file system knows about it, and its first bytes.
class OtherDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(QString kind READ kind NOTIFY loaded)
  Q_PROPERTY(QVariantList details READ details NOTIFY loaded)  // {label, value}
  Q_PROPERTY(QString note READ note NOTIFY loaded)
  Q_PROPERTY(QString program READ program NOTIFY programChanged)
  Q_PROPERTY(QString hexOffsets READ hexOffsets NOTIFY loaded)
  Q_PROPERTY(QString hexPrintable READ hexPrintable NOTIFY loaded)
  Q_PROPERTY(QString hexZero READ hexZero NOTIFY loaded)
  Q_PROPERTY(QString hexOther READ hexOther NOTIFY loaded)

 public:
  static const ViewerType kType;

  struct Data {
    QVariantList details;
    HexDump hex;
  };

  OtherDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;

  qint64 memoryCost() const override { return 65'536; }

  QString kind() const;

  QVariantList details() const { return data_.details; }

  QString note() const;

  QString program() const { return program_; }  // the one that Return opens it with

  QString hexOffsets() const { return data_.hex.offsets; }

  QString hexPrintable() const { return data_.hex.printable; }

  QString hexZero() const { return data_.hex.zero; }

  QString hexOther() const { return data_.hex.other; }

 Q_SIGNALS:
  void loaded();
  void programChanged();

 private:
  JobPool& jobs_;
  Job reading_;
  Job asking_;
  Data data_;
  QString program_;
};

}  // namespace peek
