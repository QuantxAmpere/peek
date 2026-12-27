#pragma once

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "text/TextContent.hpp"
#include "viewers/json/JsonContent.hpp"

namespace peek {

// JSON as a tree. The text itself is there too: for those who ask for it, and if the file is broken.
class JsonDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(peek::JsonContent* tree READ tree CONSTANT)
  Q_PROPERTY(peek::TextContent* source READ source CONSTANT)
  Q_PROPERTY(QString mistake READ mistake NOTIFY mistakeChanged)  // why there is no tree
  Q_PROPERTY(int mistakeLine READ mistakeLine NOTIFY mistakeChanged)

 public:
  static const ViewerType kType;

  JsonDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;
  qint64 memoryCost() const override;

  JsonContent* tree() { return &tree_; }

  TextContent* source() { return &source_; }

  QString mistake() const { return mistake_; }

  int mistakeLine() const { return mistakeLine_; }

  Q_INVOKABLE void loadSource();

 Q_SIGNALS:
  void mistakeChanged();

 private:
  // Either a tree, or the text with what is wrong with it.
  struct Loaded {
    std::shared_ptr<const JsonRows> rows;
    std::shared_ptr<const TextFile> source;
    JsonError mistake;
  };

  void take(Loaded loaded);

  JobPool& jobs_;
  JsonContent tree_;
  TextContent source_;
  QString mistake_;
  int mistakeLine_ = 0;
  Job loading_;
  Job loadingSource_;
};

}  // namespace peek
