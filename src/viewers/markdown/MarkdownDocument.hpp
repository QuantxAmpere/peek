#pragma once

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "text/TextContent.hpp"
#include "viewers/markdown/MarkdownSource.hpp"

namespace peek {

// A Markdown file, and its text for those who ask for it.
class MarkdownDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(peek::FlowSource* flow READ flow CONSTANT)
  Q_PROPERTY(peek::TextContent* source READ source CONSTANT)

 public:
  static const ViewerType kType;

  MarkdownDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;
  void deactivate() override;
  qint64 memoryCost() const override;

  FlowSource* flow() { return &flow_; }

  TextContent* source() { return &source_; }

  Q_INVOKABLE void setView(double width, double scale) { flow_.setView(width, scale); }

  // Follows a link inside the document: opens or closes details. Returns the address for all others, resolved
  // from where the file is; empty if there is nothing left to do.
  Q_INVOKABLE QUrl follow(const QString& target);

 private:
  struct Loaded {
    std::shared_ptr<const TextFile> file;
    std::shared_ptr<const MarkdownBlock> document;
    std::shared_ptr<const FlowLayout> layout;
    bool isAll = false;
  };

  void take(Loaded loaded);

  JobPool& jobs_;
  MarkdownSource flow_;
  TextContent source_;
  Job loading_;
};

}  // namespace peek
