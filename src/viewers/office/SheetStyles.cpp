#include "viewers/office/SheetStyles.hpp"

#include <QXmlStreamReader>
#include <algorithm>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;

// The colors with a number, from the time before there were others. The first eight are there twice.
constexpr std::array<QRgb, 56> kIndexed = {0x000000, 0xffffff, 0xff0000, 0x00ff00, 0x0000ff, 0xffff00, 0xff00ff, 0x00ffff, 0x800000, 0x008000, 0x000080, 0x808000, 0x800080, 0x008080, 0xc0c0c0, 0x808080, 0x9999ff, 0x993366, 0xffffcc,
                                           0xccffff, 0x660066, 0xff8080, 0x0066cc, 0xccccff, 0x000080, 0xff00ff, 0xffff00, 0x00ffff, 0x800080, 0x800000, 0x008080, 0x0000ff, 0x00ccff, 0xccffff, 0xccffcc, 0xffff99, 0x99ccff, 0xff99cc,
                                           0xcc99ff, 0xffcc99, 0x3366ff, 0x33cccc, 0x99cc00, 0xffcc00, 0xff9900, 0xff6600, 0x666699, 0x969696, 0x003366, 0x339966, 0x003300, 0x333300, 0x993300, 0x993366, 0x333399, 0x333333};

bool isOn(const QXmlStreamReader& xml) {
  const auto value = xml.attributes().value("val"_L1);
  return value != "0"_L1 && value != "false"_L1;
}

// Calls `read` for every element inside of the current one.
template <typename Read>
void forEachInside(QXmlStreamReader& xml, const Read& read) {
  for (int depth = 1; depth > 0 && !xml.atEnd();) {
    xml.readNext();
    if (xml.isEndElement()) --depth;
    if (!xml.isStartElement()) continue;
    ++depth;
    read();
  }
}

}  // namespace

QColor SheetStyles::tinted(const QColor& color, double tint) {
  if (tint == 0) return color;
  float hue = 0;
  float saturation = 0;
  float lightness = 0;
  color.getHslF(&hue, &saturation, &lightness);
  const auto by = static_cast<float>(std::clamp(tint, -1.0, 1.0));
  lightness = by < 0 ? lightness * (1 + by) : lightness + ((1 - lightness) * by);
  return QColor::fromHslF(hue, saturation, std::clamp(lightness, 0.0F, 1.0F)).toRgb();
}

QColor SheetStyles::color(const QXmlStreamReader& xml) const {
  const QXmlStreamAttributes attributes = xml.attributes();
  const double tint = attributes.value("tint"_L1).toDouble();
  if (attributes.hasAttribute("rgb"_L1)) {
    const auto text = attributes.value("rgb"_L1);
    bool isRight = false;
    const uint value = text.toUInt(&isRight, 16);
    // The transparency is often 0 and never meant.
    return isRight ? tinted(QColor::fromRgb(value | 0xff000000), tint) : QColor();
  }
  if (attributes.hasAttribute("theme"_L1)) {
    const std::size_t index = attributes.value("theme"_L1).toUInt();
    return index < theme_.size() ? tinted(theme_[index], tint) : QColor();
  }
  if (attributes.hasAttribute("indexed"_L1)) {
    const std::size_t index = attributes.value("indexed"_L1).toUInt();
    if (index < 8) return QColor::fromRgb(kIndexed[index]);
    return index - 8 < kIndexed.size() ? tinted(QColor::fromRgb(kIndexed[index - 8]), tint) : QColor();
  }
  return {};
}

void SheetStyles::readTheme(const QByteArray& data) {
  QXmlStreamReader xml(data);
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement || xml.name() != "clrScheme"_L1) continue;
    forEachInside(xml, [&] {
      const QXmlStreamAttributes attributes = xml.attributes();
      if (xml.name() == "srgbClr"_L1) theme_.push_back(QColor::fromString(u'#' + attributes.value("val"_L1).toString()));
      if (xml.name() == "sysClr"_L1) theme_.push_back(QColor::fromString(u'#' + attributes.value("lastClr"_L1).toString()));
    });
    break;
  }
  // The file has dark, light, dark, light; the numbers mean light, dark, light, dark.
  if (theme_.size() < 4) return;
  std::swap(theme_[0], theme_[1]);
  std::swap(theme_[2], theme_[3]);
}

void SheetStyles::readFonts(QXmlStreamReader& xml) {
  forEachInside(xml, [&] {
    if (xml.name() == "font"_L1) fonts_.emplace_back();
    if (fonts_.empty()) return;
    if (xml.name() == "b"_L1) fonts_.back().isBold = isOn(xml);
    if (xml.name() == "color"_L1) fonts_.back().color = color(xml);
  });
}

void SheetStyles::readFills(QXmlStreamReader& xml) {
  bool isSolid = false;
  forEachInside(xml, [&] {
    if (xml.name() == "fill"_L1) fills_.emplace_back();
    if (xml.name() == "patternFill"_L1) isSolid = xml.attributes().value("patternType"_L1) == "solid"_L1;
    if (xml.name() == "fgColor"_L1 && isSolid && !fills_.empty()) fills_.back() = color(xml);
  });
}

void SheetStyles::readFormats(QXmlStreamReader& xml) {
  forEachInside(xml, [&] {
    if (xml.name() == "numFmt"_L1) codes_.insert(xml.attributes().value("numFmtId"_L1).toInt(), xml.attributes().value("formatCode"_L1).toString());
  });
}

std::size_t SheetStyles::formatOf(int id, Workbook& into) {
  const auto known = formatsById_.constFind(id);
  if (known != formatsById_.cend()) return *known;
  const auto code = codes_.constFind(id);
  into.formats.push_back(code != codes_.cend() ? NumberFormat(*code) : NumberFormat::builtIn(id));
  formatsById_.insert(id, into.formats.size() - 1);
  return into.formats.size() - 1;
}

void SheetStyles::readCells(QXmlStreamReader& xml, Workbook& into) {
  forEachInside(xml, [&] {
    const QXmlStreamAttributes attributes = xml.attributes();
    if (xml.name() == "xf"_L1) {
      SheetStyle style;
      style.format = formatOf(attributes.value("numFmtId"_L1).toInt(), into);
      const std::size_t font = attributes.value("fontId"_L1).toUInt();
      const std::size_t fill = attributes.value("fillId"_L1).toUInt();
      if (font < fonts_.size()) {
        style.isBold = fonts_[font].isBold;
        style.ink = fonts_[font].color;
      }
      if (fill < fills_.size()) style.fill = fills_[fill];
      into.styles.push_back(style);
    }
    if (xml.name() == "alignment"_L1 && !into.styles.empty()) {
      const auto side = attributes.value("horizontal"_L1);
      Qt::Alignment& alignment = into.styles.back().alignment;
      if (side == "left"_L1 || side == "fill"_L1 || side == "justify"_L1) alignment = Qt::AlignLeft;
      if (side == "right"_L1) alignment = Qt::AlignRight;
      if (side == "center"_L1 || side == "centerContinuous"_L1 || side == "distributed"_L1) alignment = Qt::AlignHCenter;
    }
  });
}

void SheetStyles::read(const QByteArray& styles, const QByteArray& theme, Workbook& into) {
  SheetStyles reader;
  reader.readTheme(theme);
  into.formats.emplace_back();
  reader.formatsById_.insert(0, 0);
  QXmlStreamReader xml(styles);
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement) continue;
    if (xml.name() == "numFmts"_L1) reader.readFormats(xml);
    if (xml.name() == "fonts"_L1) reader.readFonts(xml);
    if (xml.name() == "fills"_L1) reader.readFills(xml);
    if (xml.name() == "cellXfs"_L1) reader.readCells(xml, into);
  }
}

}  // namespace peek
