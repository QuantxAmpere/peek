#pragma once

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "text/TextContent.hpp"

namespace peek {

// Source code, a log, or any other text.
class CodeDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(peek::TextContent* content READ content CONSTANT)

 public:
  static const ViewerType kType;

  CodeDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;

  qint64 memoryCost() const override { return content_.file() ? 2 * content_.file()->data().size() : 0; }

  TextContent* content() { return &content_; }

 private:
  void start(JobPriority priority, qint64 most);
  void take(std::shared_ptr<const TextFile> file, JobPriority priority);
  void describe();

  JobPool& jobs_;
  TextContent content_;
  Job loading_;
  bool isActive_ = false;
  bool isPostponed_ = false;  // too long to read all of it before anyone wants to see it
};

}  // namespace peek
