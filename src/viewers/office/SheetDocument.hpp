#pragma once

#include <QStringList>
#include <memory>

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/office/OfficeConverter.hpp"
#include "viewers/office/SheetContent.hpp"

namespace peek {

// A spreadsheet. The new files of Excel are read directly; LibreOffice turns all others into one of those
// first.
class SheetDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(peek::TableContent* content READ content CONSTANT)
  Q_PROPERTY(QStringList sheets READ sheets NOTIFY sheetsChanged)
  Q_PROPERTY(int sheet READ sheet WRITE showSheet NOTIFY sheetChanged)
  Q_PROPERTY(bool converting READ isConverting NOTIFY convertingChanged)

 public:
  static const ViewerType kType;

  SheetDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;
  void deactivate() override;
  qint64 memoryCost() const override;

  TableContent* content() { return &content_; }

  QStringList sheets() const;

  int sheet() const { return sheet_; }

  void showSheet(int index);

  bool isConverting() const { return isWaiting_; }

 Q_SIGNALS:
  void sheetsChanged();
  void sheetChanged();
  void convertingChanged();

 private:
  struct Loaded {
    std::shared_ptr<const Sheet> sheet;
    std::vector<double> widths;
    bool isAll = false;
  };

  void lookIntoCache();
  void convert();
  void open(const QByteArray& path);
  void read(int index);
  void take(int index, Loaded loaded);
  void setWaiting(bool isWaiting);
  void describe();

  Context context_;
  std::shared_ptr<OfficeConverter> converter_;  // only for the files that need it
  JobPriority priority_ = JobPriority::kInteractive;
  std::shared_ptr<const Workbook> book_;
  SheetContent content_;
  std::vector<Loaded> known_;  // the sheets that are read already
  int sheet_ = 0;
  Job opening_;
  Job reading_;
  QString output_;
  bool isWaiting_ = false;
  bool isActive_ = false;
};

}  // namespace peek
