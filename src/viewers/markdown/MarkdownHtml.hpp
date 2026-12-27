#pragma once

#include <QString>
#include <QStringView>

#include "viewers/markdown/MarkdownBuilder.hpp"

namespace peek {

// The HTML that people write in Markdown: understands the usual tags, drops the others and keeps their text.
// Remembers what is open between two calls, because Markdown hands out its pieces one by one.
class MarkdownHtml {
 public:
  explicit MarkdownHtml(MarkdownBuilder& builder) : builder_(builder) {}

  void read(QStringView html);

  // "&eacute;" for example. Stays as it is if nobody knows it.
  static QString entity(const QString& entity);

 private:
  struct Tag;

  void apply(const Tag& tag);
  bool applyInline(const Tag& tag);
  void applyBlock(const Tag& tag);
  void addText(QStringView text);

  MarkdownBuilder& builder_;
  QString skipped_;  // the tag whose content nobody wants to see
  bool isInComment_ = false;
  bool isPreformatted_ = false;
};

}  // namespace peek
