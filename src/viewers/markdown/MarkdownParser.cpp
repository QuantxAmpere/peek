#include "viewers/markdown/MarkdownParser.hpp"

#include <md4c.h>
#include <QRegularExpression>

#include "viewers/markdown/MarkdownBuilder.hpp"
#include "viewers/markdown/MarkdownHtml.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;
using Kind = MarkdownBlock::Kind;

QString attribute(const MD_ATTRIBUTE& attribute) {
  QString text;
  for (int i = 0; attribute.size > 0 && attribute.substr_offsets[i] < attribute.size; ++i) {
    const MD_OFFSET from = attribute.substr_offsets[i];
    const QString piece = QString::fromUtf8(attribute.text + from, attribute.substr_offsets[i + 1] - from);
    text += attribute.substr_types[i] == MD_TEXT_ENTITY ? MarkdownHtml::entity(piece) : piece;
  }
  return text;
}

struct Reader {
  MarkdownBuilder builder;
  MarkdownHtml html{builder};
  QString block;  // of HTML, until it is complete
  bool isInHtml = false;
  int inPicture = 0;
  MarkdownPicture picture;

  void enterBlock(MD_BLOCKTYPE type, void* detail);
  void leaveBlock(MD_BLOCKTYPE type);
  void enterSpan(MD_SPANTYPE type, void* detail);
  void leaveSpan(MD_SPANTYPE type);
  void addText(MD_TEXTTYPE type, QByteArrayView bytes);
};

void Reader::enterBlock(MD_BLOCKTYPE type, void* detail) {
  switch (type) {
    case MD_BLOCK_QUOTE:
      builder.open(Kind::kQuote);
      break;
    case MD_BLOCK_UL:
      builder.open(Kind::kList).level = -1;
      break;
    case MD_BLOCK_OL:
      builder.open(Kind::kList).level = static_cast<int>(static_cast<MD_BLOCK_OL_DETAIL*>(detail)->start);
      break;
    case MD_BLOCK_LI: {
      const auto* item = static_cast<MD_BLOCK_LI_DETAIL*>(detail);
      const int isDone = item->task_mark == ' ' ? 0 : 1;
      builder.open(Kind::kItem).level = item->is_task == 0 ? -1 : isDone;
      break;
    }
    case MD_BLOCK_HR:
      builder.addRule();
      break;
    case MD_BLOCK_H:
      builder.open(Kind::kHeading).level = static_cast<int>(static_cast<MD_BLOCK_H_DETAIL*>(detail)->level);
      break;
    case MD_BLOCK_CODE:
      builder.open(Kind::kCode).label = attribute(static_cast<MD_BLOCK_CODE_DETAIL*>(detail)->lang);
      break;
    case MD_BLOCK_HTML:
      isInHtml = true;
      block.clear();
      break;
    case MD_BLOCK_P:
      builder.open(Kind::kParagraph);
      break;
    case MD_BLOCK_TABLE:
      builder.open(Kind::kTable);
      break;
    case MD_BLOCK_TR:
      builder.open(Kind::kRow);
      break;
    case MD_BLOCK_TH:
    case MD_BLOCK_TD: {
      const MD_ALIGN align = static_cast<MD_BLOCK_TD_DETAIL*>(detail)->align;
      MarkdownBlock& cell = builder.open(Kind::kCell);
      cell.alignment = Qt::AlignLeft;
      if (align == MD_ALIGN_CENTER) cell.alignment = Qt::AlignHCenter;
      if (align == MD_ALIGN_RIGHT) cell.alignment = Qt::AlignRight;
      break;
    }
    case MD_BLOCK_DOC:
    case MD_BLOCK_THEAD:
    case MD_BLOCK_TBODY:
      break;
  }
}

void Reader::leaveBlock(MD_BLOCKTYPE type) {
  switch (type) {
    case MD_BLOCK_QUOTE:
      builder.close(Kind::kQuote);
      break;
    case MD_BLOCK_UL:
    case MD_BLOCK_OL:
      builder.close(Kind::kList);
      break;
    case MD_BLOCK_LI:
      builder.close(Kind::kItem);
      break;
    case MD_BLOCK_H:
      builder.close(Kind::kHeading);
      break;
    case MD_BLOCK_CODE:
      builder.close(Kind::kCode);
      break;
    case MD_BLOCK_HTML:
      isInHtml = false;
      html.read(block);
      break;
    case MD_BLOCK_P:
      builder.close(Kind::kParagraph);
      break;
    case MD_BLOCK_TABLE:
      builder.close(Kind::kTable);
      break;
    case MD_BLOCK_TR:
      builder.close(Kind::kRow);
      break;
    case MD_BLOCK_TH:
    case MD_BLOCK_TD:
      builder.close(Kind::kCell);
      break;
    case MD_BLOCK_HR:
    case MD_BLOCK_DOC:
    case MD_BLOCK_THEAD:
    case MD_BLOCK_TBODY:
      break;
  }
}

void Reader::enterSpan(MD_SPANTYPE type, void* detail) {
  if (type == MD_SPAN_IMG) {
    if (inPicture++ == 0)
      picture = {
          .source = attribute(static_cast<MD_SPAN_IMG_DETAIL*>(detail)->src), .alternative = {}, .link = {}};
    return;
  }
  builder.pushFormat();
  MarkdownFormat& format = builder.format();
  if (type == MD_SPAN_EM) format.isItalic = true;
  if (type == MD_SPAN_STRONG) format.isBold = true;
  if (type == MD_SPAN_CODE) format.isCode = true;
  if (type == MD_SPAN_DEL) format.isStruck = true;
  if (type == MD_SPAN_A) format.link = attribute(static_cast<MD_SPAN_A_DETAIL*>(detail)->href);
}

void Reader::leaveSpan(MD_SPANTYPE type) {
  if (type != MD_SPAN_IMG)
    builder.popFormat();
  else if (--inPicture == 0)
    builder.addPicture(std::move(picture));
}

void Reader::addText(MD_TEXTTYPE type, QByteArrayView bytes) {
  QString text;
  switch (type) {
    case MD_TEXT_NULLCHAR:
      text = QChar(QChar::ReplacementCharacter);
      break;
    case MD_TEXT_BR:
      text = QChar(QChar::LineSeparator);
      break;
    case MD_TEXT_SOFTBR:
      text = u" "_s;
      break;
    case MD_TEXT_ENTITY:
      text = MarkdownHtml::entity(QString::fromUtf8(bytes));
      break;
    case MD_TEXT_HTML:
      if (isInHtml)
        block += QString::fromUtf8(bytes);
      else if (inPicture == 0)
        html.read(QString::fromUtf8(bytes));
      return;
    case MD_TEXT_NORMAL:
    case MD_TEXT_CODE:
    case MD_TEXT_LATEXMATH:
      text = QString::fromUtf8(bytes);
      break;
  }
  if (inPicture > 0)
    picture.alternative += text;
  else
    builder.addText(text);
}

MarkdownBlock plainCell(const QString& text) {
  MarkdownBlock cell{
      .kind = Kind::kCell, .label = {}, .text = {.text = text, .runs = {}, .pictures = {}}, .children = {}};
  return cell;
}

// The settings between two lines of --- at the beginning that many tools write. Returns their length.
qsizetype readFrontMatter(QByteArrayView text, MarkdownBlock& into) {
  if (!text.startsWith("---\n") && !text.startsWith("---\r\n")) return 0;
  const qsizetype start = text.indexOf('\n') + 1;
  qsizetype end = start - 1;
  do {
    end = text.indexOf("\n---", end);
    if (end < 0) return 0;
    end += 4;
  } while (end < text.size() && text[end] != '\n' && text[end] != '\r');
  const QString inside = QString::fromUtf8(text.sliced(start, std::max<qsizetype>(0, end - 4 - start)));
  static const QRegularExpression kPair(u"^([\\w.-]+):\\s+(.+)$"_s);
  MarkdownBlock table{.kind = Kind::kTable, .level = 1, .label = {}, .text = {}, .children = {}};
  for (const QString& line : inside.split(u'\n', Qt::SkipEmptyParts)) {
    const auto match = kPair.match(line.trimmed());
    if (!match.hasMatch() || line.startsWith(u' ')) {
      // More than pairs of names and values.
      into.children.push_back({.kind = Kind::kCode,
                               .label = u"yaml"_s,
                               .text = {.text = inside, .runs = {}, .pictures = {}},
                               .children = {}});
      return end;
    }
    MarkdownBlock row{.kind = Kind::kRow, .label = {}, .text = {}, .children = {}};
    row.children = {plainCell(match.captured(1)), plainCell(match.captured(2))};
    table.children.push_back(std::move(row));
  }
  if (!table.children.empty()) into.children.push_back(std::move(table));
  return end;
}

// "> [!NOTE]" and the four others.
void findLabels(MarkdownBlock& block) {
  for (MarkdownBlock& child : block.children)
    findLabels(child);
  if (block.kind != Kind::kQuote || block.children.empty()) return;
  static const QRegularExpression kLabel(u"^\\[!(NOTE|TIP|IMPORTANT|WARNING|CAUTION)\\]\\s*"_s,
                                         QRegularExpression::CaseInsensitiveOption);
  MarkdownText& first = block.children.front().text;
  const auto match = kLabel.match(first.text);
  if (!match.hasMatch()) return;
  block.label = match.captured(1).toLower();
  const qsizetype length = match.capturedLength();
  first.text.remove(0, length);
  for (MarkdownRun& run : first.runs)
    run.start -= length;
  for (MarkdownPicture& picture : first.pictures)
    picture.position -= length;
  if (first.isEmpty()) block.children.erase(block.children.begin());
}

}  // namespace

MarkdownBlock parseMarkdown(QByteArrayView text) {
  MarkdownBlock front;
  text = text.sliced(readFrontMatter(text, front));
  Reader reader;
  const MD_PARSER parser{
      .abi_version = 0,
      .flags = MD_DIALECT_GITHUB,
      .enter_block =
          [](MD_BLOCKTYPE type, void* detail, void* data) {
            static_cast<Reader*>(data)->enterBlock(type, detail);
            return 0;
          },
      .leave_block =
          [](MD_BLOCKTYPE type, void* /*detail*/, void* data) {
            static_cast<Reader*>(data)->leaveBlock(type);
            return 0;
          },
      .enter_span =
          [](MD_SPANTYPE type, void* detail, void* data) {
            static_cast<Reader*>(data)->enterSpan(type, detail);
            return 0;
          },
      .leave_span =
          [](MD_SPANTYPE type, void* /*detail*/, void* data) {
            static_cast<Reader*>(data)->leaveSpan(type);
            return 0;
          },
      .text =
          [](MD_TEXTTYPE type, const MD_CHAR* bytes, MD_SIZE size, void* data) {
            static_cast<Reader*>(data)->addText(type, {bytes, static_cast<qsizetype>(size)});
            return 0;
          },
      .debug_log = nullptr,
      .syntax = nullptr,
  };
  md_parse(text.data(), static_cast<MD_SIZE>(text.size()), &parser, &reader);
  MarkdownBlock document = reader.builder.finish();
  findLabels(document);
  document.children.insert(document.children.begin(), std::make_move_iterator(front.children.begin()),
                           std::make_move_iterator(front.children.end()));
  return document;
}

}  // namespace peek
