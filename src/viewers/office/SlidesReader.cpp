#include "viewers/office/SlidesReader.hpp"

#include "viewers/office/RunLook.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr double kEmuPerPoint = 12700;
constexpr auto kPresentation = "ppt/presentation.xml";
constexpr double kTitleSize = 40;  // points, if nobody says anything
constexpr double kTextSize = 24;
constexpr double kOtherSize = 18;
constexpr double kBulletIndent = 18;
constexpr double kInset = 7;  // between the edge of a box and its text

double number(const QXmlStreamReader& xml, QLatin1StringView name) {
  return xml.attributes().value(name).toDouble();
}

bool isShape(QStringView name) {
  return name == "sp"_L1 || name == "pic"_L1 || name == "graphicFrame"_L1;
}

}  // namespace

Result<Draft> SlidesReader::read(const QByteArray& path, const std::stop_token& stop) {
  const auto parts = ZipParts::read(
      path,
      [](const QByteArray& name) {
        const bool isPart = name.startsWith("ppt/slides/") || name.startsWith("ppt/slideLayouts/") ||
                            name.startsWith("ppt/slideMasters/") || name.startsWith("ppt/_rels/");
        return name == kPresentation || (isPart && (name.endsWith(".xml") || name.endsWith(".rels")));
      },
      stop);
  if (!parts) return std::unexpected(parts.error());
  SlidesReader reader(*parts);
  Result<Draft> draft = reader.readAll(stop);
  if (!draft || reader.pictures_.empty()) return draft;
  const auto pictures =
      ZipParts::read(path, [&](const QByteArray& name) { return reader.pictures_.contains(name); }, stop);
  if (pictures) {
    for (const QByteArray& name : reader.pictures_)
      draft->pictures.insert(QString::fromUtf8(name), pictures->find(name));
  }
  return draft;
}

Result<Draft> SlidesReader::readAll(const std::stop_token& stop) {
  Draft draft;
  draft.page = {960, 540};
  for (const QByteArray& slide : slides(draft.page)) {
    if (stop.stop_requested() || draft.slides.size() >= Draft::kMostSlides) break;
    draft.slides.push_back(readSlide(slide));
  }
  if (draft.slides.empty()) return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = {}});
  return draft;
}

std::vector<QByteArray> SlidesReader::slides(QSizeF& page) const {
  std::vector<QByteArray> names;
  const auto targets = parts_.relations(kPresentation);
  QXmlStreamReader xml(parts_.find(kPresentation));
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement) continue;
    if (xml.name() == "sldSz"_L1) {
      const QSizeF size = QSizeF(number(xml, "cx"_L1), number(xml, "cy"_L1)) / kEmuPerPoint;
      if (size.width() > 36 && size.height() > 36) page = size;
    }
    if (xml.name() == "sldId"_L1)
      names.push_back(targets.value(xml.attributes().value("r:id"_L1).toString()));
  }
  std::erase_if(names, [](const QByteArray& name) { return name.isEmpty(); });
  return names;
}

SlidesReader::Places SlidesReader::placesOf(const QByteArray& layout) const {
  Places places;
  // The layout knows better than the master behind it.
  QByteArray master;
  for (const QByteArray& target : parts_.relations(layout)) {
    if (target.startsWith("ppt/slideMasters/")) master = target;
  }
  for (const QByteArray& part : {master, layout}) {
    QXmlStreamReader xml(parts_.find(part));
    while (!xml.atEnd()) {
      if (xml.readNext() != QXmlStreamReader::StartElement || !isShape(xml.name())) continue;
      const Box box = readShape(xml, {});
      if (!box.hasPlace) continue;
      if (!box.type.isEmpty()) places.insert(box.type, box.box.area);
      if (!box.number.isEmpty()) places.insert(box.number, box.box.area);
    }
  }
  return places;
}

std::vector<DraftBox> SlidesReader::readSlide(const QByteArray& name) {
  const auto targets = parts_.relations(name);
  Places places;
  for (const QByteArray& target : targets) {
    if (target.startsWith("ppt/slideLayouts/")) places = placesOf(target);
  }
  std::vector<DraftBox> boxes;
  QXmlStreamReader xml(parts_.find(name));
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement || !isShape(xml.name())) continue;
    Box shape = readShape(xml, targets);
    if (!shape.hasPlace) {
      const auto byNumber = places.constFind(shape.number);
      shape.box.area =
          byNumber != places.cend() && !shape.number.isEmpty() ? *byNumber : places.value(shape.type);
    }
    if (shape.box.area.isEmpty()) continue;
    if (!shape.box.picture.isEmpty()) pictures_.insert(shape.box.picture.toUtf8());
    boxes.push_back(std::move(shape.box));
  }
  return boxes;
}

SlidesReader::Box SlidesReader::readShape(QXmlStreamReader& xml, const QHash<QString, QByteArray>& targets) {
  Box shape;
  const QString kind = xml.name().toString();
  while (!xml.atEnd()) {
    xml.readNext();
    if (xml.isEndElement() && xml.name() == kind) break;
    if (!xml.isStartElement()) continue;
    const auto name = xml.name();
    if (name == "ph"_L1) {
      shape.type = xml.attributes().value("type"_L1).toString();
      if (shape.type == "ctrTitle"_L1) shape.type = u"title"_s;
      if (shape.type.isEmpty()) shape.type = u"body"_s;
      shape.number = xml.attributes().value("idx"_L1).toString();
    } else if (name == "off"_L1) {
      shape.box.area.moveTo(QPointF(number(xml, "x"_L1), number(xml, "y"_L1)) / kEmuPerPoint);
    } else if (name == "ext"_L1 && xml.attributes().hasAttribute("cx"_L1)) {
      shape.box.area.setSize(QSizeF(number(xml, "cx"_L1), number(xml, "cy"_L1)) / kEmuPerPoint);
      shape.hasPlace = true;
    } else if (name == "blip"_L1) {
      shape.box.picture = QString::fromUtf8(targets.value(xml.attributes().value("r:embed"_L1).toString()));
    } else if (name == "txBody"_L1) {
      readText(xml, shape);
    } else if (name == "tbl"_L1) {
      shape.box.html +=
          u"<table border=\"1\" cellspacing=\"0\" cellpadding=\"6\" width=\"100%\" style=\"border-collapse:collapse\">"_s;
      while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isEndElement() && xml.name() == "tbl"_L1) break;
        if (xml.isStartElement() && xml.name() == "tr"_L1) shape.box.html += u"<tr>"_s;
        if (xml.isEndElement() && xml.name() == "tr"_L1) shape.box.html += u"</tr>"_s;
        if (!xml.isStartElement() || xml.name() != "txBody"_L1) continue;
        shape.box.html += u"<td>"_s;
        readText(xml, shape);
        shape.box.html += u"</td>"_s;
      }
      shape.box.html += u"</table>"_s;
    }
  }
  return shape;
}

void SlidesReader::readText(QXmlStreamReader& xml, Box& box) {
  const double size = box.type == "title"_L1                               ? kTitleSize
                      : box.type == "body"_L1 || box.type == "subTitle"_L1 ? kTextSize
                                                                           : kOtherSize;
  while (!xml.atEnd()) {
    xml.readNext();
    if (xml.isEndElement() && xml.name() == "txBody"_L1) return;
    if (xml.isStartElement() && xml.name() == "p"_L1)
      box.box.html += readParagraph(xml, size, box.type == "body"_L1);
  }
}

QString SlidesReader::readParagraph(QXmlStreamReader& xml, double size, bool hasBullets) {
  QString text;
  QString alignment;
  int level = 0;
  RunLook look;
  while (!xml.atEnd()) {
    xml.readNext();
    if (xml.isEndElement() && xml.name() == "p"_L1) break;
    if (!xml.isStartElement()) continue;
    const auto name = xml.name();
    if (name == "pPr"_L1) {
      const auto side = xml.attributes().value("algn"_L1);
      alignment = side == "ctr"_L1 ? u"center"_s : side == "r"_L1 ? u"right"_s : QString();
      level = xml.attributes().value("lvl"_L1).toInt();
    } else if (name == "buNone"_L1) {
      hasBullets = false;
    } else if (name == "buChar"_L1 || name == "buAutoNum"_L1) {
      hasBullets = true;
    } else if (name == "r"_L1) {
      look = {};
    } else if (name == "rPr"_L1) {
      const QXmlStreamAttributes attributes = xml.attributes();
      if (attributes.hasAttribute("sz"_L1)) look.size = number(xml, "sz"_L1) / 100;
      if (attributes.hasAttribute("b"_L1)) look.isBold = attributes.value("b"_L1) == "1"_L1;
      if (attributes.hasAttribute("i"_L1)) look.isItalic = attributes.value("i"_L1) == "1"_L1;
    } else if (name == "t"_L1) {
      text += look.html(xml.readElementText());
    } else if (name == "br"_L1) {
      text += u"<br/>"_s;
    }
  }
  BlockSpace space{.before = size / 6,
                   .after = size / 6,
                   .left = kInset + (kBulletIndent * (level + (hasBullets ? 1 : 0))),
                   .right = kInset};
  if (hasBullets && !text.isEmpty()) {
    space.indent = -kBulletIndent;
    text.prepend(u"•&nbsp;&nbsp;"_s);
  }
  return u"<p style=\"font-family:'Calibri';font-size:"_s + QString::number(size) + u"pt;"_s + space.css() +
         u'"' + (alignment.isEmpty() ? QString() : u" align=\""_s + alignment + u'"') + u'>' +
         (text.isEmpty() ? u"&nbsp;"_s : text) + u"</p>"_s;
}

}  // namespace peek
