#include "viewers/office/WordReader.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr double kEmuPerPixel = 9525;
constexpr double kTwipsPerPoint = 20;
constexpr double kListIndent = 18;  // points
constexpr std::size_t kMostPictures = 12;

QString value(const QXmlStreamReader& xml, QLatin1StringView name = "val"_L1) {
  for (const QXmlStreamAttribute& attribute : xml.attributes()) {
    if (attribute.name() == name) return attribute.value().toString();
  }
  return {};
}

}  // namespace

WordReader::WordReader(const ZipParts& parts)
    : xml_(parts.find(kBody)),
      styles_(parts.find("word/styles.xml"), parts.find("word/numbering.xml")),
      targets_(parts.relations(kBody)) {
  readPage(parts.find(kBody));
}

Result<Draft> WordReader::read(const QByteArray& path, const std::stop_token& stop) {
  const auto parts = ZipParts::read(
      path,
      [](const QByteArray& name) {
        return name == kBody || name == ZipParts::relationsOf(kBody) || name == "word/styles.xml" ||
               name == "word/numbering.xml";
      },
      stop);
  if (!parts) return std::unexpected(parts.error());
  WordReader reader(*parts);
  reader.readBody(stop);
  Draft draft = std::move(reader.draft_);
  if (draft.html.isEmpty()) return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = {}});
  draft.html = u"<html><body style=\"white-space:pre-wrap;\">"_s + draft.html + u"</body></html>"_s;
  if (reader.pictures_.empty()) return draft;
  const auto pictures =
      ZipParts::read(path, [&](const QByteArray& name) { return reader.pictures_.contains(name); }, stop);
  if (pictures) {
    for (const QByteArray& name : reader.pictures_)
      draft.pictures.insert(QString::fromUtf8(name), pictures->find(name));
  }
  return draft;
}

// The size of the last pages is at the very end, which a draft may never get to.
void WordReader::readPage(const QByteArray& body) {
  const qsizetype start = body.lastIndexOf("<w:sectPr");
  if (start < 0) return;
  QXmlStreamReader xml;
  xml.setNamespaceProcessing(false);
  xml.addData(body.mid(start));
  const auto number = [&xml](QLatin1StringView name) {
    return xml.attributes().value(name).toDouble() / kTwipsPerPoint;
  };
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement) continue;
    if (xml.qualifiedName() == "w:pgSz"_L1) {
      const QSizeF size(number("w:w"_L1), number("w:h"_L1));
      if (size.width() > 72 && size.height() > 72) draft_.page = size;
    }
    if (xml.qualifiedName() == "w:pgMar"_L1) {
      const QMarginsF margins(number("w:left"_L1), number("w:top"_L1), number("w:right"_L1),
                              number("w:bottom"_L1));
      const bool isSane = margins.left() + margins.right() < draft_.page.width() - 36 &&
                          std::abs(margins.top()) + std::abs(margins.bottom()) < draft_.page.height() - 36;
      if (isSane)
        draft_.margins = {margins.left(), std::abs(margins.top()), margins.right(),
                          std::abs(margins.bottom())};
    }
  }
}

void WordReader::readBody(const std::stop_token& stop) {
  while (!xml_.atEnd() && draft_.html.size() < Draft::kMostText && !stop.stop_requested()) {
    if (xml_.readNext() != QXmlStreamReader::StartElement) continue;
    if (xml_.name() == "p"_L1) readParagraph();
    if (xml_.name() == "tbl"_L1) readTable();
    if (xml_.name() == "sectPr"_L1) xml_.skipCurrentElement();
  }
}

void WordReader::readParagraph() {
  QString text;
  // A break inside of this one is meant for what comes after it.
  const bool startsPage = std::exchange(startsPage_, false);
  ParagraphLook look = styles_.paragraph({});
  while (!xml_.atEnd()) {
    xml_.readNext();
    if (xml_.isEndElement() && xml_.name() == "p"_L1) break;
    if (!xml_.isStartElement()) continue;
    const auto name = xml_.name();
    if (name == "pPr"_L1) {
      QString style;
      const ParagraphLook own = WordStyles::readParagraph(xml_, &style);
      look = styles_.paragraph(style);
      look.add(own);
    } else if (name == "r"_L1) {
      readRun({}, text);
    } else if (name == "del"_L1 || name == "moveFrom"_L1 || name == "Fallback"_L1) {
      xml_.skipCurrentElement();
    }
  }
  QString css = look.run.css();
  BlockSpace space{
      .before = look.before.value_or(0), .after = look.after.value_or(0), .left = look.left.value_or(0)};
  QString label;
  if (look.list > 0) {
    if (space.left <= 0) space.left = styles_.indentOf(look.list, look.level);
    if (space.left <= 0) space.left = kListIndent * (look.level + 1);
    label = styles_.nextLabel(look.list, look.level).toHtmlEscaped();
    if (!label.isEmpty()) {
      space.indent = -kListIndent;
      label += u"&nbsp;&nbsp;&nbsp;"_s;
    }
  }
  css += space.css();
  if (look.lineHeight) css += u"line-height:%1%;"_s.arg(*look.lineHeight * 100);
  if (look.startsPage || startsPage) css += u"page-break-before:always;"_s;
  const QString alignment =
      look.alignment.isEmpty() ? QString() : u" align=\""_s + look.alignment.toHtmlEscaped() + u'"';
  draft_.html += u"<p"_s + alignment + u" style=\""_s + css + u"\">"_s + label +
                 (text.isEmpty() ? u"&nbsp;"_s : text) + u"</p>"_s;
}

void WordReader::readRun(const RunLook& around, QString& into) {
  RunLook look = around;
  while (!xml_.atEnd()) {
    xml_.readNext();
    if (xml_.isEndElement() && xml_.name() == "r"_L1) return;
    if (!xml_.isStartElement()) continue;
    const auto name = xml_.name();
    if (name == "rPr"_L1) {
      QString style;
      const RunLook own = WordStyles::readRun(xml_, &style);
      look.add(styles_.run(style));
      look.add(own);
    } else if (name == "t"_L1) {
      into += look.html(xml_.readElementText(QXmlStreamReader::SkipChildElements));
    } else if (name == "tab"_L1) {
      into += u"&nbsp;&nbsp;&nbsp;&nbsp;"_s;
    } else if (name == "br"_L1) {
      if (value(xml_, "type"_L1) == "page"_L1)
        startsPage_ = true;
      else
        into += u"<br/>"_s;
    } else if (name == "drawing"_L1) {
      readPicture(into);
    } else if (name != "AlternateContent"_L1 && name != "Choice"_L1) {
      xml_.skipCurrentElement();
    }
  }
}

void WordReader::readPicture(QString& into) {
  QSizeF size;
  while (!xml_.atEnd()) {
    xml_.readNext();
    if (xml_.isEndElement() && xml_.name() == "drawing"_L1) return;
    if (!xml_.isStartElement()) continue;
    if (xml_.name() == "extent"_L1)
      size = QSizeF(value(xml_, "cx"_L1).toDouble(), value(xml_, "cy"_L1).toDouble()) / kEmuPerPixel;
    // What a text box says would be read as a part of this paragraph.
    if (xml_.name() == "txbxContent"_L1) xml_.skipCurrentElement();
    if (xml_.name() != "blip"_L1 || size.isEmpty()) continue;
    const QByteArray target = targets_.value(value(xml_, "embed"_L1));
    if (target.isEmpty() || pictures_.size() >= kMostPictures) continue;
    pictures_.insert(target);
    into += u"<img src=\"%1\" width=\"%2\" height=\"%3\"/>"_s.arg(QString::fromUtf8(target).toHtmlEscaped())
                .arg(qRound(size.width()))
                .arg(qRound(size.height()));
  }
}

void WordReader::readTable() {
  draft_.html +=
      u"<table border=\"1\" cellspacing=\"0\" cellpadding=\"4\" style=\"border-collapse:collapse\">"_s;
  while (!xml_.atEnd()) {
    xml_.readNext();
    if (xml_.isEndElement() && xml_.name() == "tbl"_L1) break;
    if (xml_.isEndElement() && xml_.name() == "tr"_L1) draft_.html += u"</tr>"_s;
    if (!xml_.isStartElement()) continue;
    if (xml_.name() == "tr"_L1) draft_.html += u"<tr>"_s;
    if (xml_.name() == "tc"_L1) readCell();
  }
  draft_.html += u"</table>"_s;
}

void WordReader::readCell() {
  int columns = 1;
  int width = 0;  // pixels
  QString fill;
  bool isOpen = false;
  const auto open = [&] {
    if (std::exchange(isOpen, true)) return;
    draft_.html += u"<td colspan=\""_s + QString::number(columns) + u'"';
    if (width > 0) draft_.html += u" width=\""_s + QString::number(width) + u'"';
    if (!fill.isEmpty()) draft_.html += u" bgcolor=\"#"_s + fill + u'"';
    draft_.html += u'>';
  };
  while (!xml_.atEnd()) {
    xml_.readNext();
    if (xml_.isEndElement() && xml_.name() == "tc"_L1) break;
    if (!xml_.isStartElement()) continue;
    if (xml_.name() == "gridSpan"_L1) columns = std::clamp(value(xml_).toInt(), 1, 60);
    if (xml_.name() == "tcW"_L1 && value(xml_, "type"_L1) == "dxa"_L1)
      width = qRound(value(xml_, "w"_L1).toDouble() / kTwipsPerPoint * 96 / 72);
    if (xml_.name() == "shd"_L1) {
      // Only what comes before the text belongs to the cell itself.
      const QString color = value(xml_, "fill"_L1);
      if (!isOpen && color.size() == 6) fill = color;
    }
    if (xml_.name() == "p"_L1) {
      open();
      readParagraph();
    } else if (xml_.name() == "tbl"_L1) {
      open();
      readTable();
    }
  }
  open();
  draft_.html += u"</td>"_s;
}

}  // namespace peek
