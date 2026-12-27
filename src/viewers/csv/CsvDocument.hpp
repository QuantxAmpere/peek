#pragma once

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/csv/CsvContent.hpp"

namespace peek {

// A table with separated values.
class CsvDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(peek::TableContent* content READ content CONSTANT)

 public:
  static const ViewerType kType;

  CsvDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;

  qint64 memoryCost() const override { return content_.file() ? content_.file()->text().utf8.size() : 0; }

  TableContent* content() { return &content_; }

 private:
  struct Loaded {
    std::shared_ptr<const CsvFile> file;
    CsvColumns columns;
    bool isAll = false;
  };

  void start(JobPriority priority, qint64 most);
  void take(Loaded loaded);
  void describe();

  JobPool& jobs_;
  CsvContent content_;
  Job loading_;
  bool isActive_ = false;
  bool isPostponed_ = false;  // too long to read all of it before anyone wants to see it
};

}  // namespace peek
