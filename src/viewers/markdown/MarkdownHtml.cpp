#include "viewers/markdown/MarkdownHtml.hpp"

#include <QHash>
#include <QMutex>
#include <QSet>
#include <QTextDocumentFragment>
#include <algorithm>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;
using Kind = MarkdownBlock::Kind;

bool isSpace(QChar character) {
  return character.isSpace();
}

QString decodeEntities(QStringView text) {
  QString result;
  qsizetype at = 0;
  while (at < text.size()) {
    const qsizetype start = text.indexOf(u'&', at);
    const qsizetype end = start < 0 ? -1 : text.indexOf(u';', start);
    if (end < 0) break;
    result += text.sliced(at, start - at);
    if (end - start > 32) {
      result += u'&';
      at = start + 1;
      continue;
    }
    result += MarkdownHtml::entity(text.sliced(start, end + 1 - start).toString());
    at = end + 1;
  }
  return result + text.sliced(at);
}

}  // namespace

struct MarkdownHtml::Tag {
  QString name;  // lower case
  bool isEnd = false;
  QHash<QString, QString> attributes;

  static Tag parse(QStringView inside);
};

MarkdownHtml::Tag MarkdownHtml::Tag::parse(QStringView inside) {
  Tag tag;
  if (inside.startsWith(u'/')) {
    tag.isEnd = true;
    inside = inside.sliced(1);
  }
  qsizetype at = 0;
  const auto word = [&](auto isEnd) {
    const qsizetype start = at;
    while (at < inside.size() && !isEnd(inside[at]))
      ++at;
    return inside.sliced(start, at - start);
  };
  const auto skipSpace = [&] {
    while (at < inside.size() && (isSpace(inside[at]) || inside[at] == u'/'))
      ++at;
  };
  tag.name = word([](QChar each) { return isSpace(each) || each == u'/'; }).toString().toLower();
  for (skipSpace(); at < inside.size(); skipSpace()) {
    const QString name =
        word([](QChar each) { return isSpace(each) || each == u'=' || each == u'/'; }).toString().toLower();
    skipSpace();
    QString value;
    if (at < inside.size() && inside[at] == u'=') {
      ++at;
      while (at < inside.size() && isSpace(inside[at]))
        ++at;
      if (at < inside.size() && (inside[at] == u'"' || inside[at] == u'\'')) {
        const QChar quote = inside[at++];
        value = word([quote](QChar each) { return each == quote; }).toString();
        ++at;
      } else {
        value = word(isSpace).toString();
      }
    } else if (name.isEmpty()) {
      ++at;  // nothing that makes sense
    }
    tag.attributes.insert(name, decodeEntities(value));
  }
  return tag;
}

QString MarkdownHtml::entity(const QString& entity) {
  static QMutex mutex;
  static QHash<QString, QString> known;
  const QMutexLocker lock(&mutex);
  const auto found = known.constFind(entity);
  if (found != known.cend()) return *found;
  // Qt knows all of them, but only tells in this way. A space would get lost at the ends.
  const QString text = QTextDocumentFragment::fromHtml(u"x"_s + entity + u"x"_s).toPlainText();
  return *known.insert(entity, text.size() > 2 ? text.sliced(1, text.size() - 2) : entity);
}

void MarkdownHtml::read(QStringView html) {
  qsizetype at = 0;
  while (at < html.size()) {
    if (isInComment_) {
      const qsizetype end = html.indexOf("-->"_L1, at);
      if (end < 0) return;
      isInComment_ = false;
      at = end + 3;
      continue;
    }
    const qsizetype start = html.indexOf(u'<', at);
    addText(html.sliced(at, (start < 0 ? html.size() : start) - at));
    if (start < 0) return;
    if (html.sliced(start).startsWith("<!--"_L1)) {
      isInComment_ = true;
      at = start + 4;
      continue;
    }
    // A > between quotes does not end the tag.
    qsizetype end = start + 1;
    QChar quote;
    while (end < html.size() && (html[end] != u'>' || !quote.isNull())) {
      if (html[end] == quote)
        quote = QChar();
      else if (quote.isNull() && (html[end] == u'"' || html[end] == u'\''))
        quote = html[end];
      ++end;
    }
    if (end > start + 1) apply(Tag::parse(html.sliced(start + 1, end - start - 1)));
    at = end + 1;
  }
}

void MarkdownHtml::addText(QStringView text) {
  if (!skipped_.isEmpty() || text.isEmpty()) return;
  if (isPreformatted_) {
    builder_.addText(decodeEntities(text));
    return;
  }
  // Any amount of space is one.
  QString plain;
  bool wasSpace = false;
  for (const QChar each : text) {
    if (!isSpace(each)) plain += each;
    if (isSpace(each) && !wasSpace) plain += u' ';
    wasSpace = isSpace(each);
  }
  builder_.addText(decodeEntities(plain));
}

bool MarkdownHtml::applyInline(const Tag& tag) {
  static const QHash<QString, void (*)(MarkdownFormat&)> kFormats = {
      {u"b"_s, [](MarkdownFormat& format) { format.isBold = true; }},
      {u"strong"_s, [](MarkdownFormat& format) { format.isBold = true; }},
      {u"i"_s, [](MarkdownFormat& format) { format.isItalic = true; }},
      {u"em"_s, [](MarkdownFormat& format) { format.isItalic = true; }},
      {u"s"_s, [](MarkdownFormat& format) { format.isStruck = true; }},
      {u"del"_s, [](MarkdownFormat& format) { format.isStruck = true; }},
      {u"strike"_s, [](MarkdownFormat& format) { format.isStruck = true; }},
      {u"u"_s, [](MarkdownFormat& format) { format.isUnderlined = true; }},
      {u"ins"_s, [](MarkdownFormat& format) { format.isUnderlined = true; }},
      {u"code"_s, [](MarkdownFormat& format) { format.isCode = true; }},
      {u"tt"_s, [](MarkdownFormat& format) { format.isCode = true; }},
      {u"samp"_s, [](MarkdownFormat& format) { format.isCode = true; }},
      {u"kbd"_s, [](MarkdownFormat& format) { format.isKey = true; }},
      {u"sup"_s, [](MarkdownFormat& format) { format.shift = 1; }},
      {u"sub"_s, [](MarkdownFormat& format) { format.shift = -1; }},
  };
  if (tag.name == "a"_L1) {
    if (tag.isEnd) {
      builder_.popFormat();
    } else {
      builder_.pushFormat();
      builder_.format().link = tag.attributes.value(u"href"_s);
    }
    return true;
  }
  const auto format = kFormats.constFind(tag.name);
  if (format == kFormats.cend()) return false;
  if (tag.isEnd) {
    builder_.popFormat();
  } else {
    builder_.pushFormat();
    (*format)(builder_.format());
  }
  return true;
}

void MarkdownHtml::apply(const Tag& tag) {
  if (!skipped_.isEmpty()) {
    if (tag.isEnd && tag.name == skipped_) skipped_.clear();
    return;
  }
  if (applyInline(tag)) return;
  const QString& name = tag.name;
  if (name == "br"_L1) {
    builder_.addText(QString(QChar::LineSeparator));
  } else if (name == "img"_L1) {
    builder_.addPicture({.source = tag.attributes.value(u"src"_s),
                         .alternative = tag.attributes.value(u"alt"_s),
                         .width = tag.attributes.value(u"width"_s).toDouble(),
                         .link = {}});
  } else if ((name == "script"_L1 || name == "style"_L1 || name == "title"_L1) && !tag.isEnd) {
    skipped_ = name;
  } else if (name == "hr"_L1) {
    builder_.addRule();
  } else {
    applyBlock(tag);
  }
}

void MarkdownHtml::applyBlock(const Tag& tag) {
  static const QHash<QString, Kind> kBlocks = {
      {u"ul"_s, Kind::kList},           {u"ol"_s, Kind::kList},    {u"li"_s, Kind::kItem},
      {u"blockquote"_s, Kind::kQuote},  {u"pre"_s, Kind::kCode},   {u"details"_s, Kind::kDetails},
      {u"summary"_s, Kind::kParagraph}, {u"h1"_s, Kind::kHeading}, {u"h2"_s, Kind::kHeading},
      {u"h3"_s, Kind::kHeading},        {u"h4"_s, Kind::kHeading}, {u"h5"_s, Kind::kHeading},
      {u"h6"_s, Kind::kHeading}};
  static const QSet<QString> kGroups = {u"p"_s, u"div"_s, u"center"_s, u"tr"_s, u"table"_s};
  const QString& name = tag.name;
  const bool isCentered = name == "center"_L1 || tag.attributes.value(u"align"_s) == "center"_L1;
  if (kGroups.contains(name)) {
    builder_.endParagraph();
    builder_.alignment = !tag.isEnd && isCentered ? Qt::AlignHCenter : Qt::AlignLeft;
    return;
  }
  if (name == "td"_L1 || name == "th"_L1) {
    if (tag.isEnd) builder_.addText(u"   ");
    return;
  }
  const auto kind = kBlocks.constFind(name);
  if (kind == kBlocks.cend()) return;
  if (*kind == Kind::kCode) isPreformatted_ = !tag.isEnd;
  if (tag.isEnd) {
    builder_.close(*kind);
    return;
  }
  MarkdownBlock& block = builder_.open(*kind);
  if (*kind == Kind::kHeading) block.level = name[1].digitValue();
  if (*kind == Kind::kHeading && isCentered) block.alignment = Qt::AlignHCenter;
  if (*kind == Kind::kList) block.level = name == "ol"_L1 ? 1 : -1;
  if (*kind == Kind::kItem) block.level = -1;
  if (*kind == Kind::kDetails && tag.attributes.contains(u"open"_s)) block.label = u"open"_s;
  // The first paragraph of the details, whatever is in it.
  if (*kind == Kind::kParagraph) block.label = u"summary"_s;
}

}  // namespace peek
