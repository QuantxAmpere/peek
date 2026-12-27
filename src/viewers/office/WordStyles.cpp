#include "viewers/office/WordStyles.hpp"

#include <QXmlStreamReader>
#include <array>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr double kPerPoint = 20;  // twentieths of a point are the unit of most lengths
constexpr int kDeepest = 20;      // styles that are based on each other, so that a circle ends

QString value(const QXmlStreamReader& xml, QLatin1StringView name = "val"_L1) {
  for (const QXmlStreamAttribute& attribute : xml.attributes()) {
    if (attribute.name() == name) return attribute.value().toString();
  }
  return {};
}

bool isOn(const QXmlStreamReader& xml) {
  const QString given = value(xml);
  return given != "0"_L1 && given != "false"_L1 && given != "none"_L1;
}

QString letters(int number, char16_t first) {
  QString text;
  for (; number > 0; number = (number - 1) / 26)
    text.prepend(QChar(first + ((number - 1) % 26)));
  return text;
}

QString roman(int number) {
  constexpr std::array<std::pair<int, const char*>, 13> kSigns = {{{1000, "m"},
                                                                   {900, "cm"},
                                                                   {500, "d"},
                                                                   {400, "cd"},
                                                                   {100, "c"},
                                                                   {90, "xc"},
                                                                   {50, "l"},
                                                                   {40, "xl"},
                                                                   {10, "x"},
                                                                   {9, "ix"},
                                                                   {5, "v"},
                                                                   {4, "iv"},
                                                                   {1, "i"}}};
  QString text;
  if (number > 4000) return QString::number(number);
  for (const auto& [size, sign] : kSigns) {
    for (; number >= size; number -= size)
      text += QLatin1StringView(sign);
  }
  return text;
}

QString inFormat(int number, const QString& format) {
  if (format == "lowerLetter"_L1) return letters(number, u'a');
  if (format == "upperLetter"_L1) return letters(number, u'A');
  if (format == "lowerRoman"_L1) return roman(number);
  if (format == "upperRoman"_L1) return roman(number).toUpper();
  return QString::number(number);
}

template <typename T>
void replace(std::optional<T>& value, const std::optional<T>& by) {
  if (by) value = by;
}

}  // namespace

void ParagraphLook::add(const ParagraphLook& other) {
  replace(before, other.before);
  replace(after, other.after);
  replace(lineHeight, other.lineHeight);
  replace(left, other.left);
  if (!other.alignment.isEmpty()) alignment = other.alignment;
  if (other.list != 0) {
    list = other.list;
    level = other.level;
  }
  startsPage = startsPage || other.startsPage;
  run.add(other.run);
}

WordStyles::WordStyles(const QByteArray& styles, const QByteArray& numbering) {
  readStyles(styles);
  readNumbering(numbering);
}

RunLook WordStyles::readRun(QXmlStreamReader& xml, QString* style) {
  RunLook look;
  while (xml.readNextStartElement()) {
    const auto name = xml.name();
    if (name == "rFonts"_L1) {
      look.font = value(xml, "ascii"_L1);
      // Themes are not read. Nearly all of them have this one, or a similar one, for texts.
      if (look.font.isEmpty() && !value(xml, "asciiTheme"_L1).isEmpty()) look.font = u"Calibri"_s;
    }
    if (name == "b"_L1) look.isBold = isOn(xml);
    if (name == "i"_L1) look.isItalic = isOn(xml);
    if (name == "u"_L1) look.isUnderlined = isOn(xml);
    if (name == "strike"_L1) look.isStruck = isOn(xml);
    if (name == "sz"_L1) look.size = value(xml).toDouble() / 2;
    if (name == "vertAlign"_L1)
      look.shift = value(xml) == "superscript"_L1 ? 1 : value(xml) == "subscript"_L1 ? -1 : 0;
    if (name == "color"_L1 && value(xml).size() == 6) look.color = u'#' + value(xml);
    if (name == "rStyle"_L1 && style != nullptr) *style = value(xml);
    xml.skipCurrentElement();
  }
  return look;
}

ParagraphLook WordStyles::readParagraph(QXmlStreamReader& xml, QString* style) {
  constexpr double kPerLine = 240;
  ParagraphLook look;
  const auto points = [&xml](QLatin1StringView name) -> std::optional<double> {
    const QString given = value(xml, name);
    return given.isEmpty() ? std::nullopt : std::optional(given.toDouble() / kPerPoint);
  };
  while (xml.readNextStartElement()) {
    const auto name = xml.name();
    if (name == "numPr"_L1) {
      while (xml.readNextStartElement()) {
        if (xml.name() == "numId"_L1) look.list = value(xml).toInt();
        if (xml.name() == "ilvl"_L1) look.level = value(xml).toInt();
        xml.skipCurrentElement();
      }
      continue;
    }
    if (name == "pStyle"_L1 && style != nullptr) *style = value(xml);
    if (name == "jc"_L1) {
      const QString side = value(xml);
      look.alignment = side == "both"_L1    ? u"justify"_s
                       : side == "end"_L1   ? u"right"_s
                       : side == "start"_L1 ? u"left"_s
                                            : side;
    }
    if (name == "spacing"_L1) {
      look.before = points("before"_L1);
      look.after = points("after"_L1);
      const QString rule = value(xml, "lineRule"_L1);
      if (const double line = value(xml, "line"_L1).toDouble();
          line > 0 && (rule.isEmpty() || rule == "auto"_L1))
        look.lineHeight = line / kPerLine;
    }
    if (name == "ind"_L1) {
      look.left = points("left"_L1);
      if (!look.left) look.left = points("start"_L1);
    }
    if (name == "pageBreakBefore"_L1) look.startsPage = isOn(xml);
    xml.skipCurrentElement();
  }
  return look;
}

void WordStyles::readStyles(const QByteArray& data) {
  QXmlStreamReader xml(data);
  Style* current = nullptr;
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement) continue;
    const auto name = xml.name();
    if (name == "style"_L1) {
      const QString id = value(xml, "styleId"_L1);
      if (value(xml, "type"_L1) == "paragraph"_L1 && value(xml, "default"_L1) == "1"_L1) defaultStyle_ = id;
      current = &styles_[id];
    } else if (name == "basedOn"_L1 && current != nullptr) {
      current->base = value(xml);
    } else if (name == "pPr"_L1) {
      const ParagraphLook look = readParagraph(xml);
      (current != nullptr ? current->look : defaults_).add(look);
    } else if (name == "rPr"_L1) {
      const RunLook look = readRun(xml);
      (current != nullptr ? current->look : defaults_).run.add(look);
    }
  }
}

void WordStyles::readNumbering(const QByteArray& data) {
  QXmlStreamReader xml(data);
  int kind = -1;
  int list = 0;
  Level* level = nullptr;
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement) continue;
    const auto name = xml.name();
    if (name == "abstractNum"_L1) kind = value(xml, "abstractNumId"_L1).toInt();
    if (name == "lvl"_L1 && list == 0) level = &kinds_[kind][value(xml, "ilvl"_L1).toInt()];
    if (name == "num"_L1) {
      list = value(xml, "numId"_L1).toInt();
      level = nullptr;
    }
    if (name == "abstractNumId"_L1 && list != 0) kindOf_[list] = value(xml).toInt();
    if (level == nullptr) continue;
    if (name == "numFmt"_L1) level->format = value(xml);
    if (name == "lvlText"_L1) level->text = value(xml);
    if (name == "start"_L1) level->start = value(xml).toInt();
    if (name == "ind"_L1)
      level->left = std::max(value(xml, "left"_L1).toDouble(), value(xml, "start"_L1).toDouble()) / kPerPoint;
  }
}

ParagraphLook WordStyles::resolve(const QString& id) const {
  std::vector<const Style*> chain;
  for (auto style = styles_.constFind(id); style != styles_.cend() && chain.size() < kDeepest;
       style = styles_.constFind(style->base))
    chain.push_back(&*style);
  ParagraphLook look;
  while (!chain.empty()) {
    look.add(chain.back()->look);
    chain.pop_back();
  }
  return look;
}

ParagraphLook WordStyles::paragraph(const QString& id) const {
  ParagraphLook look = defaults_;
  look.add(resolve(id.isEmpty() ? defaultStyle_ : id));
  return look;
}

RunLook WordStyles::run(const QString& id) const {
  return id.isEmpty() ? RunLook() : resolve(id).run;
}

double WordStyles::indentOf(int list, int level) const {
  const auto kind = kinds_.constFind(kindOf_.value(list, -1));
  return kind == kinds_.cend() || !kind->contains(level) ? 0 : kind->at(level).left;
}

QString WordStyles::nextLabel(int list, int level) {
  const auto kind = kinds_.constFind(kindOf_.value(list, -1));
  if (kind == kinds_.cend() || !kind->contains(level)) return u"•"_s;
  std::map<int, int>& counts = counts_[list];
  const Level& own = kind->at(level);
  // Deeper ones begin anew.
  counts.erase(counts.upper_bound(level), counts.end());
  const auto [count, isFirst] = counts.try_emplace(level, own.start);
  if (!isFirst) ++count->second;
  // The signs of bullets are in fonts that only Windows has.
  if (own.format == "bullet"_L1) return level % 2 == 0 ? u"•"_s : u"◦"_s;
  if (own.format == "none"_L1) return {};
  QString label = own.text;
  for (const auto& [each, look] : *kind) {
    if (each > level) break;
    const auto known = counts.find(each);
    label.replace(u'%' + QString::number(each + 1),
                  inFormat(known == counts.end() ? look.start : known->second, look.format));
  }
  return label;
}

}  // namespace peek
