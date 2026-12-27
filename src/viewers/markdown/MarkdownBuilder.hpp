#pragma once

#include <QStringView>
#include <vector>

#include "viewers/markdown/MarkdownBlock.hpp"

namespace peek {

// Puts together a tree of blocks from what a parser comes across: Markdown, and the HTML that is in it.
class MarkdownBuilder {
 public:
  using Kind = MarkdownBlock::Kind;

  MarkdownBuilder();

  // A block that can hold others or text. close() also closes what was forgotten to be closed inside.
  MarkdownBlock& open(Kind kind);
  void close(Kind kind);

  bool isIn(Kind kind) const;

  void addText(QStringView text);
  void addPicture(MarkdownPicture picture);
  void addRule();
  // The paragraph is over, if there is one that nobody has opened explicitly.
  void endParagraph();

  MarkdownFormat& format() { return formats_.back(); }

  void pushFormat() { formats_.emplace_back(formats_.back()); }

  void popFormat();

  Qt::Alignment alignment = Qt::AlignLeft;  // of the next paragraphs

  MarkdownBlock finish();

 private:
  static bool holdsText(Kind kind);

  MarkdownBlock& textBlock();
  void closeTop();

  std::vector<MarkdownBlock> open_;
  std::vector<MarkdownFormat> formats_;
  bool isImplicit_ = false;  // the paragraph on top was opened by a text
  int detailsCount_ = 0;
};

}  // namespace peek
