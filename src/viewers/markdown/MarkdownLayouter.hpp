#pragma once

#include <QSet>
#include <QSizeF>
#include <functional>
#include <stop_token>

#include "viewers/markdown/MarkdownBlock.hpp"
#include "viewers/markdown/TextLayouter.hpp"

namespace peek {

// What a document gets laid out for.
struct MarkdownView {
  double width = 820;
  double scale = 1;   // of the normal size of everything
  QSet<int> toggled;  // the numbers of the details that are not as the document wants them
};

// Gives every block of a document its place, from top to bottom.
class MarkdownLayouter {
 public:
  // Says how large a picture is, from its header; empty if there is none.
  using Measure = std::function<QSizeF(const QString&)>;

  MarkdownLayouter(TextLayouter texts, MarkdownView view, Measure measure)
      : texts_(std::move(texts)), view_(std::move(view)), measure_(std::move(measure)) {}

  // Links to something in the program itself begin with this.
  static constexpr QStringView kDetails = u"details:";

  FlowLayout lay(const MarkdownBlock& document, const std::stop_token& stop);

 private:
  struct Area {
    double x = 0;
    double width = 0;
  };

  void add(const std::vector<MarkdownBlock>& blocks, Area area, double gap);
  void add(const MarkdownBlock& block, Area area);
  void addParagraph(const MarkdownText& text, Area area, const TextLook& look);
  void addPictures(std::span<const MarkdownPicture> pictures, Area area, Qt::Alignment alignment);
  void addHeading(const MarkdownBlock& block, Area area);
  void addCode(const MarkdownBlock& block, Area area);
  void addQuote(const MarkdownBlock& block, Area area);
  void addList(const MarkdownBlock& block, Area area);
  void addItem(const MarkdownBlock& block, int number, Area area);
  void addTable(const MarkdownBlock& block, Area area);
  void addDetails(const MarkdownBlock& block, Area area);
  void addBox(const QRectF& area, const FlowBox& box);
  std::vector<double> columnWidths(const MarkdownBlock& table, double width) const;

  double scaled(double length) const { return std::round(length * view_.scale); }

  const Palette& palette() const { return texts_.palette(); }

  TextLook textLook() const;

  TextLayouter texts_;
  MarkdownView view_;
  Measure measure_;
  FlowLayout flow_;
  double y_ = 0;
  QColor textColor_;
  std::stop_token stop_;
};

}  // namespace peek
