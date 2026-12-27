#include "viewers/markdown/MarkdownBuilder.hpp"

#include <algorithm>
#include <utility>

namespace peek {

MarkdownBuilder::MarkdownBuilder() : open_(1), formats_(1) {}

bool MarkdownBuilder::holdsText(Kind kind) {
  return kind == Kind::kParagraph || kind == Kind::kHeading || kind == Kind::kCode || kind == Kind::kCell;
}

MarkdownBlock& MarkdownBuilder::open(Kind kind) {
  endParagraph();
  MarkdownBlock& block = open_.emplace_back();
  block.kind = kind;
  block.alignment = alignment;
  if (kind == Kind::kDetails) block.level = detailsCount_++;
  return block;
}

void MarkdownBuilder::closeTop() {
  MarkdownBlock block = std::move(open_.back());
  open_.pop_back();
  isImplicit_ = false;
  if (block.kind == Kind::kParagraph && block.text.isEmpty()) return;
  open_.back().children.push_back(std::move(block));
}

void MarkdownBuilder::close(Kind kind) {
  if (!isIn(kind)) return;
  while (open_.back().kind != kind)
    closeTop();
  closeTop();
}

bool MarkdownBuilder::isIn(Kind kind) const {
  return std::ranges::contains(open_, kind, &MarkdownBlock::kind);
}

void MarkdownBuilder::endParagraph() {
  if (isImplicit_) closeTop();
}

MarkdownBlock& MarkdownBuilder::textBlock() {
  if (!holdsText(open_.back().kind)) {
    open(Kind::kParagraph);
    isImplicit_ = true;
  }
  return open_.back();
}

void MarkdownBuilder::addText(QStringView text) {
  if (text.isEmpty()) return;
  // Space between two blocks is not a paragraph.
  if (!holdsText(open_.back().kind) && text.trimmed().isEmpty()) return;
  MarkdownText& into = textBlock().text;
  const qsizetype start = into.text.size();
  into.text += text;
  if (format() == MarkdownFormat()) return;
  if (!into.runs.empty() && into.runs.back().format == format() &&
      into.runs.back().start + into.runs.back().length == start) {
    into.runs.back().length += text.size();
  } else {
    into.runs.push_back({.start = start, .length = text.size(), .format = format()});
  }
}

void MarkdownBuilder::addPicture(MarkdownPicture picture) {
  MarkdownText& into = textBlock().text;
  picture.position = into.text.size();
  picture.link = format().link;
  into.pictures.push_back(std::move(picture));
}

void MarkdownBuilder::addRule() {
  open(Kind::kRule);
  closeTop();
}

void MarkdownBuilder::popFormat() {
  if (formats_.size() > 1) formats_.pop_back();
}

MarkdownBlock MarkdownBuilder::finish() {
  while (open_.size() > 1)
    closeTop();
  return std::move(open_.front());
}

}  // namespace peek
