#include "viewers/markdown/TextLayouter.hpp"

#include <QTextOption>
#include <algorithm>
#include <cmath>

namespace peek {
namespace {

constexpr double kLineHeight = 1.55;
constexpr double kCodeSize = 0.88;
constexpr double kShiftedSize = 0.75;

// Where a piece of a text is: a rectangle for every line that it goes through.
std::vector<QRectF> areasOf(const QTextLayout& layout, qsizetype start, qsizetype length) {
  std::vector<QRectF> areas;
  const auto from = static_cast<int>(start);
  const auto to = static_cast<int>(start + length);
  for (int i = 0; i < layout.lineCount(); ++i) {
    const QTextLine line = layout.lineAt(i);
    const int lineEnd = line.textStart() + line.textLength();
    if (lineEnd <= from || line.textStart() >= to) continue;
    const double left = line.cursorToX(std::max(from, line.textStart()));
    const double right = line.cursorToX(std::min(to, lineEnd));
    areas.emplace_back(std::min(left, right), line.y(), std::abs(right - left), line.height());
  }
  return areas;
}

}  // namespace

QTextCharFormat TextLayouter::formatOf(const MarkdownFormat& format, const TextLook& look) const {
  QTextCharFormat result;
  double size = look.size;
  if (format.isCode || format.isKey) {
    result.setFontFamilies(mono_.families());
    size *= kCodeSize;
  }
  if (format.shift != 0) size *= kShiftedSize;
  result.setProperty(QTextFormat::FontPixelSize, static_cast<int>(std::lround(size)));
  result.setFontWeight(look.isBold || format.isBold ? QFont::Bold : QFont::Normal);
  result.setFontItalic(format.isItalic);
  result.setFontStrikeOut(format.isStruck);
  result.setFontUnderline(format.isUnderlined);
  result.setForeground(format.link.isEmpty() ? look.color : palette_.accent);
  return result;
}

TextLayouter::Laid TextLayouter::lay(const MarkdownText& text, const TextLook& look, double width) const {
  Laid laid;
  QFont font = ui_;
  font.setPixelSize(std::max(1, static_cast<int>(std::lround(look.size))));
  laid.layout = std::make_shared<QTextLayout>(text.text, font);
  laid.layout->setCacheEnabled(true);
  QTextOption option(look.alignment);
  option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
  laid.layout->setTextOption(option);

  // Qt wants every character in one range only.
  QList<QTextLayout::FormatRange> formats;
  qsizetype done = 0;
  const auto add = [&](qsizetype end, const MarkdownFormat& format) {
    if (end > done)
      formats.append({.start = static_cast<int>(done),
                      .length = static_cast<int>(end - done),
                      .format = formatOf(format, look)});
    done = std::max(done, end);
  };
  for (const MarkdownRun& run : text.runs) {
    add(run.start, {});
    add(run.start + run.length, run.format);
  }
  add(text.text.size(), {});
  laid.layout->setFormats(formats);

  const double lineHeight = std::round(look.size * (look.size > 20 ? 1.3 : kLineHeight));
  laid.layout->beginLayout();
  while (true) {
    QTextLine line = laid.layout->createLine();
    if (!line.isValid()) break;
    line.setLineWidth(width);
    // Emoji and other fonts are higher; they get the room that they need, and the others stay in their
    // rhythm.
    const double height = std::max(lineHeight, line.height());
    line.setPosition({0, std::round(laid.height + ((height - line.height()) / 2))});
    laid.height += height;
    laid.width = std::max(laid.width, line.naturalTextWidth());
  }
  laid.layout->endLayout();
  return laid;
}

void TextLayouter::place(const Laid& laid, const MarkdownText& text, QPointF at, FlowLayout& into) const {
  at = {std::round(at.x()), std::round(at.y())};
  for (const MarkdownRun& run : text.runs) {
    if (!run.format.isCode && !run.format.isKey && run.format.link.isEmpty()) continue;
    for (const QRectF& area : areasOf(*laid.layout, run.start, run.length)) {
      if (run.format.isCode || run.format.isKey) {
        const FlowBox box{
            .fill = palette_.surface, .edge = run.format.isKey ? palette_.line : QColor(), .radius = 4};
        into.fragments.push_back(
            {.area = area.translated(at).adjusted(-2, 0, 2, 0).toAlignedRect(), .what = box});
      }
      if (!run.format.link.isEmpty())
        into.links.push_back({.area = area.translated(at), .target = run.format.link});
    }
  }
  into.fragments.push_back({.area = {at, QSizeF(laid.layout->boundingRect().right(), laid.height)},
                            .what = FlowText{.layout = laid.layout}});
}

}  // namespace peek
