#include "viewers/markdown/MarkdownLayouter.hpp"

#include <QUrl>
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

#include "blocks/Ink.hpp"
#include "text/Highlighter.hpp"
#include "text/Languages.hpp"
#include "text/LineText.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;
using Kind = MarkdownBlock::Kind;

constexpr double kSize = 16;
constexpr double kCodeSize = 14;
constexpr double kGap = 16;
constexpr std::array kHeadings = {2.0, 1.55, 1.25, 1.1, 1.0, 1.0};

MarkdownText plain(const QString& text) {
  return {.text = text, .runs = {}, .pictures = {}};
}

// As GitHub makes them: "What's new?" → "whats-new"
QString anchorOf(const QString& heading) {
  QString name;
  for (const QChar each : heading.trimmed().toLower()) {
    if (each.isLetterOrNumber() || each == u'-' || each == u'_') name += each;
    if (each == u' ') name += u'-';
  }
  return name;
}

}  // namespace

FlowLayout MarkdownLayouter::lay(const MarkdownBlock& document, const std::stop_token& stop) {
  stop_ = stop;
  textColor_ = palette().text;
  flow_.width = view_.width;
  y_ = scaled(32);
  add(document.children, {.x = 0, .width = view_.width}, scaled(kGap));
  flow_.height = y_ + scaled(48);
  flow_.finish();
  return std::move(flow_);
}

TextLook MarkdownLayouter::textLook() const {
  return {.size = kSize * view_.scale, .color = textColor_};
}

void MarkdownLayouter::add(const std::vector<MarkdownBlock>& blocks, Area area, double gap) {
  bool isFirst = true;
  for (const MarkdownBlock& block : blocks) {
    if (stop_.stop_requested()) return;
    if (!isFirst) y_ += gap;
    if (!isFirst && block.kind == Kind::kHeading) y_ += scaled(kGap / 2);
    isFirst = false;
    flow_.landmarks.push_back(y_);
    add(block, area);
  }
}

void MarkdownLayouter::add(const MarkdownBlock& block, Area area) {
  switch (block.kind) {
    case Kind::kParagraph: {
      TextLook look = textLook();
      look.alignment = block.alignment;
      addParagraph(block.text, area, look);
      break;
    }
    case Kind::kHeading:
      addHeading(block, area);
      break;
    case Kind::kCode:
      addCode(block, area);
      break;
    case Kind::kQuote:
      addQuote(block, area);
      break;
    case Kind::kList:
      addList(block, area);
      break;
    case Kind::kItem:
      addItem(block, -1, area);
      break;
    case Kind::kTable:
      addTable(block, area);
      break;
    case Kind::kRule:
      y_ += scaled(8);
      addBox({area.x, y_, area.width, 1}, {.fill = palette().line, .edge = {}});
      y_ += scaled(8);
      break;
    case Kind::kDetails:
      addDetails(block, area);
      break;
    case Kind::kDocument:
    case Kind::kRow:
    case Kind::kCell:
      add(block.children, area, scaled(kGap));
      break;
  }
}

void MarkdownLayouter::addBox(const QRectF& area, const FlowBox& box) {
  flow_.fragments.push_back({.area = area.toAlignedRect(), .what = box});
}

void MarkdownLayouter::addParagraph(const MarkdownText& text, Area area, const TextLook& look) {
  const auto addText = [&](const MarkdownText& part) {
    if (part.text.trimmed().isEmpty()) return;
    const auto laid = texts_.lay(part, look, area.width);
    texts_.place(laid, part, {area.x, y_}, flow_);
    y_ += laid.height;
  };
  if (text.pictures.empty()) {
    addText(text);
    return;
  }
  // Pictures stand between the lines, next to each other as long as there is only space between them.
  qsizetype done = 0;
  for (std::size_t i = 0; i < text.pictures.size();) {
    const auto partBetween = [&](qsizetype from, qsizetype to) {
      MarkdownText part = plain(text.text.sliced(from, to - from));
      for (const MarkdownRun& run : text.runs) {
        const qsizetype start = std::max(run.start, from);
        const qsizetype end = std::min(run.start + run.length, to);
        if (start < end)
          part.runs.push_back({.start = start - from, .length = end - start, .format = run.format});
      }
      return part;
    };
    const qsizetype position = text.pictures[i].position;
    addText(partBetween(done, position));
    std::size_t next = i + 1;
    while (
        next < text.pictures.size() &&
        QStringView(text.text).sliced(position, text.pictures[next].position - position).trimmed().isEmpty())
      ++next;
    addPictures(std::span(text.pictures).subspan(i, next - i), area, look.alignment);
    done = text.pictures[next - 1].position;
    i = next;
    if (i == text.pictures.size()) addText(partBetween(done, text.text.size()));
  }
}

void MarkdownLayouter::addPictures(std::span<const MarkdownPicture> pictures, Area area,
                                   Qt::Alignment alignment) {
  struct Placed {
    const MarkdownPicture* picture;
    QSizeF size;
    MarkdownText label;  // what stands there instead
    TextLayouter::Laid laid;
  };

  const double space = scaled(6);
  std::vector<Placed> row;
  const auto flush = [&] {
    if (row.empty()) return;
    double width = -space;
    double height = 0;
    for (const Placed& each : row) {
      width += each.size.width() + space;
      height = std::max(height, each.size.height());
    }
    double x = area.x + (alignment.testFlag(Qt::AlignHCenter) ? std::round((area.width - width) / 2) : 0);
    for (const Placed& each : row) {
      const QRectF place(QPointF(x, y_ + height - each.size.height()), each.size);
      if (each.laid.layout) {
        addBox(place, {.fill = palette().surface, .edge = palette().line, .radius = 4});
        texts_.place(each.laid, each.label, place.topLeft() + QPointF(scaled(8), scaled(2)), flow_);
      } else {
        flow_.fragments.push_back({.area = place, .what = FlowPicture{.path = each.picture->source}});
      }
      if (!each.picture->link.isEmpty()) flow_.links.push_back({.area = place, .target = each.picture->link});
      x += each.size.width() + space;
    }
    y_ += height + space;
    row.clear();
  };
  double used = 0;
  for (const MarkdownPicture& picture : pictures) {
    Placed placed{.picture = &picture, .size = measure_(picture.source), .label = {}, .laid = {}};
    if (placed.size.isEmpty()) {
      const QString host = QUrl(picture.source).host();
      const QString what = picture.alternative.isEmpty() ? u"Picture"_s : picture.alternative;
      placed.label = plain(what + u" · "_s + (host.isEmpty() ? u"not found"_s : host));
      const TextLook look{.size = 13 * view_.scale, .color = palette().textDim};
      placed.laid = texts_.lay(placed.label, look, area.width - scaled(16));
      placed.size = {std::ceil(placed.laid.width) + scaled(16), placed.laid.height + scaled(4)};
    } else {
      const double wanted = picture.width > 0 ? picture.width : placed.size.width();
      const double width = std::min(area.width, wanted * view_.scale);
      placed.size = QSizeF(width, placed.size.height() * width / placed.size.width()).toSize();
    }
    if (!row.empty() && used + placed.size.width() > area.width) {
      flush();
      used = 0;
    }
    used += placed.size.width() + space;
    row.push_back(std::move(placed));
  }
  flush();
}

void MarkdownLayouter::addHeading(const MarkdownBlock& block, Area area) {
  const auto level = static_cast<std::size_t>(std::clamp(block.level, 1, 6));
  TextLook look = textLook();
  look.size *= kHeadings[level - 1];
  look.isBold = true;
  look.alignment = block.alignment;
  const QString name = anchorOf(block.text.text);
  QString unique = name;
  for (int i = 1; flow_.anchors.contains(unique); ++i)
    unique = name + u'-' + QString::number(i);
  flow_.anchors.insert(unique, y_);
  addParagraph(block.text, area, look);
  if (level <= 2) {
    y_ += scaled(6);
    addBox({area.x, y_, area.width, 1}, {.fill = palette().line, .edge = {}});
    y_ += 1;
  }
}

void MarkdownLayouter::addCode(const MarkdownBlock& block, Area area) {
  QString text = block.text.text;
  while (text.endsWith(u'\n'))
    text.chop(1);
  const auto file = std::make_shared<const TextFile>(text.toUtf8());
  const auto tree = SyntaxTree::parse(file, languageCalled(block.label), stop_);
  const LineSpans spans = tree ? tree->spans(0, file->lineCount()) : LineSpans();
  QFont font = texts_.mono();
  font.setPixelSize(std::max(1, static_cast<int>(std::lround(kCodeSize * view_.scale))));
  const double lineHeight = std::round(kCodeSize * view_.scale * 1.5);
  const double padding = scaled(14);
  const std::size_t box = flow_.fragments.size();
  flow_.fragments.emplace_back();
  const double top = y_;
  y_ += padding;
  static const std::vector<ByteSpan> kNone;
  for (qint64 i = 0; i < file->lineCount(); ++i) {
    const auto index = static_cast<std::size_t>(i);
    const LineText line = showLine(file->line(i), index < spans.size() ? spans[index] : kNone);
    auto layout = std::make_shared<QTextLayout>(line.text, font);
    layout->setCacheEnabled(true);
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout->setTextOption(option);
    QList<QTextLayout::FormatRange> formats;
    int done = 0;
    const auto addFormat = [&](int end, const TextStyle& style) {
      QTextCharFormat format;
      format.setForeground(inkColor(style.ink, palette()));
      if (style.isBold) format.setFontWeight(QFont::Bold);
      if (style.isItalic) format.setFontItalic(true);
      if (end > done) formats.append({.start = done, .length = end - done, .format = format});
      done = std::max(done, end);
    };
    for (const TextSpan& span : line.spans) {
      addFormat(span.start, {.ink = Ink::kCodeText});
      addFormat(span.start + span.length, span.style);
    }
    addFormat(static_cast<int>(line.text.size()), {.ink = Ink::kCodeText});
    layout->setFormats(formats);
    layout->beginLayout();
    double height = 0;
    double width = 0;
    // Lines that are too long go on in the next one, a bit further to the right.
    while (true) {
      QTextLine part = layout->createLine();
      if (!part.isValid()) break;
      const double indent = height > 0 ? scaled(24) : 0;
      part.setLineWidth(area.width - (2 * padding) - indent);
      part.setPosition({indent, height});
      height += lineHeight;
      width = std::max(width, indent + part.naturalTextWidth());
    }
    layout->endLayout();
    if (!line.text.isEmpty())
      flow_.fragments.push_back(
          {.area = {area.x + padding, y_, width, height}, .what = FlowText{.layout = std::move(layout)}});
    y_ += std::max(height, lineHeight);
  }
  y_ += padding;
  flow_.fragments[box] = {.area = QRectF(area.x, top, area.width, y_ - top).toAlignedRect(),
                          .what = FlowBox{.fill = palette().codeBackground, .edge = {}, .radius = 6}};
  if (block.label.isEmpty()) return;
  const TextLook look{.size = 12 * view_.scale, .color = palette().code[8], .alignment = Qt::AlignRight};
  const MarkdownText label = plain(block.label);
  texts_.place(texts_.lay(label, look, area.width - scaled(20)), label,
               {area.x + scaled(10), top + scaled(4)}, flow_);
}

void MarkdownLayouter::addQuote(const MarkdownBlock& block, Area area) {
  QColor color = palette().line;
  if (block.label == "note"_L1 || block.label == "important"_L1) color = palette().accent;
  if (block.label == "tip"_L1) color = palette().success;
  if (block.label == "warning"_L1) color = palette().warning;
  if (block.label == "caution"_L1) color = palette().error;
  const std::size_t bar = flow_.fragments.size();
  flow_.fragments.emplace_back();
  const double top = y_;
  const Area inside{.x = area.x + scaled(20), .width = area.width - scaled(20)};
  if (!block.label.isEmpty()) {
    TextLook look = textLook();
    look.isBold = true;
    look.color = color;
    addParagraph(plain(block.label.first(1).toUpper() + block.label.sliced(1)), inside, look);
    y_ += scaled(4);
  } else {
    color = palette().accent;
  }
  const QColor before = std::exchange(textColor_, block.label.isEmpty() ? palette().textDim : textColor_);
  add(block.children, inside, scaled(kGap));
  textColor_ = before;
  flow_.fragments[bar] = {.area = QRectF(area.x, top, scaled(4), y_ - top).toAlignedRect(),
                          .what = FlowBox{.fill = color, .edge = {}}};
}

void MarkdownLayouter::addList(const MarkdownBlock& block, Area area) {
  int number = block.level;
  bool isFirst = true;
  for (const MarkdownBlock& item : block.children) {
    if (stop_.stop_requested()) return;
    if (!isFirst) y_ += scaled(4);
    isFirst = false;
    flow_.landmarks.push_back(y_);
    addItem(item, number, area);
    if (number >= 0) ++number;
  }
}

void MarkdownLayouter::addItem(const MarkdownBlock& block, int number, Area area) {
  const double indent = scaled(28);
  const double top = y_;
  if (block.level >= 0) {
    const double size = scaled(14);
    const QRectF box(area.x + scaled(4), y_ + scaled(5), size, size);
    const bool isDone = block.level == 1;
    addBox(box, {.fill = isDone ? palette().accent : QColor(),
                 .edge = isDone ? palette().accent : palette().textDim,
                 .radius = 3});
    if (isDone) {
      const MarkdownText check = plain(u"✓"_s);
      const TextLook look{.size = 12 * view_.scale,
                          .isBold = true,
                          .color = palette().onAccent,
                          .alignment = Qt::AlignHCenter};
      const auto laid = texts_.lay(check, look, size);
      texts_.place(laid, check, {box.x(), box.center().y() - (laid.height / 2)}, flow_);
    }
  } else {
    TextLook look = textLook();
    look.color = palette().textDim;
    look.alignment = Qt::AlignRight;
    const MarkdownText mark = plain(number < 0 ? u"•"_s : QString::number(number) + u'.');
    // Numbers with many digits reach further to the left.
    const double width = scaled(60);
    texts_.place(texts_.lay(mark, look, width), mark, {area.x + indent - scaled(8) - width, y_}, flow_);
  }
  add(block.children, {.x = area.x + indent, .width = area.width - indent}, scaled(kGap / 2));
  y_ = std::max(y_, top + std::round(textLook().size * 1.55));
}

std::vector<double> MarkdownLayouter::columnWidths(const MarkdownBlock& table, double width) const {
  std::vector<double> widths;
  TextLook look = textLook();
  look.isBold = true;
  for (const MarkdownBlock& row : table.children) {
    widths.resize(std::max(widths.size(), row.children.size()));
    for (std::size_t i = 0; i < row.children.size(); ++i) {
      const MarkdownText& text = row.children[i].text;
      double needed = texts_.lay(text, look, 1e6).width;
      for (const MarkdownPicture& picture : text.pictures)
        needed += picture.width > 0 ? picture.width : std::max(60.0, measure_(picture.source).width());
      widths[i] = std::max(widths[i], std::ceil(needed) + scaled(24));
    }
  }
  // Those that need less than their share get all of it; the others share what is left.
  double left = width;
  std::vector<std::size_t> order(widths.size());
  std::ranges::iota(order, std::size_t{0});
  std::ranges::sort(order, {}, [&](std::size_t i) { return widths[i]; });
  for (std::size_t i = 0; i < order.size(); ++i) {
    double& each = widths[order[i]];
    each = std::floor(std::min(each, left / static_cast<double>(order.size() - i)));
    left -= each;
  }
  return widths;
}

void MarkdownLayouter::addTable(const MarkdownBlock& block, Area area) {
  const std::vector<double> widths = columnWidths(block, area.width);
  const double width = std::accumulate(widths.begin(), widths.end(), 0.0);
  const double top = y_;
  const bool hasHeader = block.level == 0;  // the settings in front of a document have none
  for (std::size_t i = 0; i < block.children.size(); ++i) {
    if (stop_.stop_requested()) return;
    const MarkdownBlock& row = block.children[i];
    const double rowTop = y_;
    const std::size_t stripe = flow_.fragments.size();
    if (i % 2 == 0) flow_.fragments.emplace_back();
    double x = area.x;
    double bottom = rowTop;
    for (std::size_t column = 0; column < row.children.size(); ++column) {
      const MarkdownBlock& cell = row.children[column];
      TextLook look = textLook();
      look.isBold = hasHeader ? i == 0 : column == 0;
      look.alignment = cell.alignment;
      y_ = rowTop + scaled(6);
      addParagraph(cell.text, {.x = x + scaled(12), .width = widths[column] - scaled(24)}, look);
      bottom = std::max(bottom, y_ + scaled(6));
      x += widths[column];
    }
    y_ = std::max(bottom, rowTop + scaled(12));
    if (i % 2 == 0) {
      flow_.fragments[stripe] = {.area = QRectF(area.x, rowTop, width, y_ - rowTop).toAlignedRect(),
                                 .what = FlowBox{.fill = palette().surface, .edge = {}}};
    }
    if (i > 0) addBox({area.x, rowTop, width, 1}, {.fill = palette().line, .edge = {}});
  }
  addBox({area.x, top, width, y_ - top}, {.fill = {}, .edge = palette().line, .radius = 1});
}

void MarkdownLayouter::addDetails(const MarkdownBlock& block, Area area) {
  const bool isOpen = (block.label == "open"_L1) != view_.toggled.contains(block.level);
  const bool hasSummary = !block.children.empty() && block.children.front().label == "summary"_L1;
  const MarkdownText summary = hasSummary ? block.children.front().text : plain(u"Details"_s);
  const double top = y_;
  const double indent = scaled(20);
  TextLook look = textLook();
  look.color = palette().textDim;
  const MarkdownText arrow = plain(isOpen ? u"▾"_s : u"▸"_s);
  texts_.place(texts_.lay(arrow, look, indent), arrow, {area.x, y_}, flow_);
  look.color = textColor_;
  look.isBold = true;
  addParagraph(summary, {.x = area.x + indent, .width = area.width - indent}, look);
  flow_.links.push_back(
      {.area = {area.x, top, area.width, y_ - top}, .target = kDetails + QString::number(block.level)});
  if (!isOpen) return;
  y_ += scaled(kGap / 2);
  const std::vector<MarkdownBlock> rest(block.children.begin() + (hasSummary ? 1 : 0), block.children.end());
  add(rest, {.x = area.x + indent, .width = area.width - indent}, scaled(kGap));
}

}  // namespace peek
