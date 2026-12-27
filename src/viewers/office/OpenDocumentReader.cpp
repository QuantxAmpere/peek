#include "viewers/office/OpenDocumentReader.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr int kDeepest = 20;
constexpr double kListIndent = 18;  // points
// What LibreOffice takes if the file does not say.
constexpr auto kTextFont = "font-family:'Liberation Serif';"_L1;
constexpr auto kSlideFont = "font-family:'Liberation Sans';"_L1;

QString value(const QXmlStreamReader& xml, QLatin1StringView name) {
  for (const QXmlStreamAttribute& attribute : xml.attributes()) {
    if (attribute.name() == name) return attribute.value().toString();
  }
  return {};
}

std::optional<double> length(const QXmlStreamReader& xml, QLatin1StringView name) {
  const QString given = value(xml, name);
  return given.isEmpty() || given.endsWith(u'%') ? std::nullopt : std::optional(pointsOf(given));
}

void readLook(const QXmlStreamReader& xml, ParagraphLook& look) {
  if (xml.name() == "text-properties"_L1) {
    if (const auto size = length(xml, "font-size"_L1)) look.run.size = size;
    if (const QString weight = value(xml, "font-weight"_L1); !weight.isEmpty())
      look.run.isBold = weight == "bold"_L1;
    if (const QString style = value(xml, "font-style"_L1); !style.isEmpty())
      look.run.isItalic = style == "italic"_L1;
    if (const QString line = value(xml, "text-underline-style"_L1); !line.isEmpty())
      look.run.isUnderlined = line != "none"_L1;
    // Fonts usually have the same name in the list of fonts as on the computer.
    if (const QString font = value(xml, "font-family"_L1); !font.isEmpty())
      look.run.font = font;
    else if (const QString named = value(xml, "font-name"_L1); !named.isEmpty())
      look.run.font = named;
    if (const QString color = value(xml, "color"_L1); color.startsWith(u'#')) look.run.color = color;
  }
  if (xml.name() == "paragraph-properties"_L1) {
    if (const auto before = length(xml, "margin-top"_L1)) look.before = before;
    if (const auto after = length(xml, "margin-bottom"_L1)) look.after = after;
    if (const auto left = length(xml, "margin-left"_L1)) look.left = left;
    const QString side = value(xml, "text-align"_L1);
    if (!side.isEmpty())
      look.alignment = side == "end"_L1 ? u"right"_s : side == "start"_L1 ? u"left"_s : side;
    if (value(xml, "break-before"_L1) == "page"_L1) look.startsPage = true;
  }
}

}  // namespace

Result<Draft> OpenDocumentReader::read(const QByteArray& path, const std::stop_token& stop) {
  const auto parts = ZipParts::read(
      path, [](const QByteArray& name) { return name == "content.xml" || name == "styles.xml"; }, stop);
  if (!parts) return std::unexpected(parts.error());
  OpenDocumentReader reader;
  reader.readStyles(parts->find("styles.xml"));
  reader.readStyles(parts->find("content.xml"));
  reader.xml_.addData(parts->find("content.xml"));
  reader.readBody(stop);
  Draft draft = std::move(reader.draft_);
  if (draft.html.isEmpty() && draft.slides.empty())
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = {}});
  if (reader.pictures_.empty()) return draft;
  const auto pictures =
      ZipParts::read(path, [&](const QByteArray& name) { return reader.pictures_.contains(name); }, stop);
  if (pictures) {
    for (const QByteArray& name : reader.pictures_)
      draft.pictures.insert(QString::fromUtf8(name), pictures->find(name));
  }
  return draft;
}

void OpenDocumentReader::readStyles(const QByteArray& data) {
  QXmlStreamReader xml(data);
  Style* current = nullptr;
  bool isSized = false;
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement) continue;
    const auto name = xml.name();
    if (name == "body"_L1) return;
    if (name == "default-style"_L1)
      current = value(xml, "family"_L1) == "paragraph"_L1 ? &styles_[QString()] : nullptr;
    if (name == "style"_L1) {
      current = &styles_[value(xml, "name"_L1)];
      current->base = value(xml, "parent-style-name"_L1);
    }
    // The first one is that of the normal pages; the others are for handouts and the like.
    if (name == "page-layout-properties"_L1 && !isSized) {
      const QSizeF page(length(xml, "page-width"_L1).value_or(0), length(xml, "page-height"_L1).value_or(0));
      if (page.width() > 72 && page.height() > 72) {
        isSized = true;
        draft_.page = page;
        const double all = length(xml, "margin"_L1).value_or(56.7);
        draft_.margins = {
            length(xml, "margin-left"_L1).value_or(all), length(xml, "margin-top"_L1).value_or(all),
            length(xml, "margin-right"_L1).value_or(all), length(xml, "margin-bottom"_L1).value_or(all)};
      }
    }
    if (current != nullptr) readLook(xml, current->look);
  }
}

ParagraphLook OpenDocumentReader::look(const QString& style) const {
  std::vector<const Style*> chain;
  for (auto each = styles_.constFind(style);
       each != styles_.cend() && chain.size() < kDeepest && !style.isEmpty();
       each = styles_.constFind(each->base)) {
    chain.push_back(&*each);
    if (each->base.isEmpty()) break;
  }
  ParagraphLook look;
  while (!chain.empty()) {
    look.add(chain.back()->look);
    chain.pop_back();
  }
  return look;
}

void OpenDocumentReader::readBody(const std::stop_token& stop) {
  while (!xml_.atEnd() && !stop.stop_requested()) {
    if (xml_.readNext() != QXmlStreamReader::StartElement) continue;
    if (xml_.name() == "text"_L1 && xml_.prefix() == "office"_L1) {
      const ParagraphLook base = styles_.value({}).look;
      draft_.html = u"<html><body style=\"white-space:pre-wrap;"_s + kTextFont + base.run.css() + u"\">"_s +
                    readTexts(stop) + u"</body></html>"_s;
      return;
    }
    if (xml_.name() == "page"_L1 && xml_.prefix() == "draw"_L1) {
      if (draft_.slides.size() >= Draft::kMostSlides) return;
      draft_.slides.emplace_back();
    }
    if (xml_.name() == "notes"_L1) xml_.skipCurrentElement();
    if (xml_.name() == "frame"_L1 && !draft_.slides.empty()) readFrame();
  }
}

void OpenDocumentReader::readFrame() {
  DraftBox box;
  box.area = {pointsOf(value(xml_, "x"_L1)), pointsOf(value(xml_, "y"_L1)), pointsOf(value(xml_, "width"_L1)),
              pointsOf(value(xml_, "height"_L1))};
  const bool isTitle = value(xml_, "class"_L1) == "title"_L1;
  while (xml_.readNextStartElement()) {
    if (xml_.name() == "text-box"_L1) {
      box.html = u"<body style=\"%1font-size:%2pt\">"_s.arg(kSlideFont).arg(isTitle ? 36 : 20) +
                 readTexts({}) + u"</body>"_s;
      continue;
    }
    if (xml_.name() == "table"_L1) box.html = readTable();
    if (xml_.name() == "image"_L1) {
      const QString picture = value(xml_, "href"_L1);
      if (picture.startsWith("Pictures/"_L1)) {
        box.picture = picture;
        pictures_.insert(picture.toUtf8());
      }
    }
    if (!xml_.isEndElement()) xml_.skipCurrentElement();
  }
  if (!box.area.isEmpty()) draft_.slides.back().push_back(std::move(box));
}

QString OpenDocumentReader::readTexts(const std::stop_token& stop) {
  QString html;
  while (!xml_.atEnd() && html.size() < Draft::kMostText && !stop.stop_requested()) {
    xml_.readNext();
    if (xml_.isEndElement()) return html;
    if (!xml_.isStartElement()) continue;
    const auto name = xml_.name();
    if (name == "p"_L1 || name == "h"_L1) {
      html += readParagraph();
    } else if (name == "list"_L1) {
      ++listLevel_;
      html += readTexts(stop);
      --listLevel_;
    } else if (name == "list-item"_L1 || name == "list-header"_L1) {
      startsItem_ = name == "list-item"_L1;
      html += readTexts(stop);
    } else if (name == "section"_L1 || name == "index-body"_L1 || name == "table-of-content"_L1) {
      html += readTexts(stop);
    } else if (name == "table"_L1) {
      html += readTable();
    } else {
      xml_.skipCurrentElement();
    }
  }
  return html;
}

QString OpenDocumentReader::readParagraph() {
  ParagraphLook own = styles_.value({}).look;
  own.add(look(value(xml_, "style-name"_L1)));
  QString text;
  std::vector<RunLook> spans(1);  // those that are open; each belongs to an element
  int depth = 1;
  std::vector<int> depths = {0};
  while (!xml_.atEnd() && depth > 0) {
    xml_.readNext();
    if (xml_.isCharacters()) text += spans.back().html(xml_.text().toString());
    if (xml_.isEndElement()) {
      if (depths.back() == depth) {
        spans.pop_back();
        depths.pop_back();
      }
      --depth;
    }
    if (!xml_.isStartElement()) continue;
    ++depth;
    const auto name = xml_.name();
    if (name == "span"_L1) {
      RunLook inside = spans.back();
      inside.add(look(value(xml_, "style-name"_L1)).run);
      spans.push_back(inside);
      depths.push_back(depth);
    } else if (name == "s"_L1) {
      text += u"&nbsp;"_s.repeated(std::clamp(value(xml_, "c"_L1).toInt(), 1, 100));
    } else if (name == "tab"_L1) {
      text += u"&nbsp;&nbsp;&nbsp;&nbsp;"_s;
    } else if (name == "line-break"_L1) {
      text += u"<br/>"_s;
    } else if (name == "frame"_L1) {
      const QSizeF size =
          QSizeF(pointsOf(value(xml_, "width"_L1)), pointsOf(value(xml_, "height"_L1))) * 96 / 72;
      QString picture;
      while (xml_.readNextStartElement()) {
        if (xml_.name() == "image"_L1 && picture.isEmpty()) picture = value(xml_, "href"_L1);
        xml_.skipCurrentElement();
      }
      --depth;
      if (!picture.startsWith("Pictures/"_L1) || size.isEmpty()) continue;
      pictures_.insert(picture.toUtf8());
      text += u"<img src=\"%1\" width=\"%2\" height=\"%3\"/>"_s.arg(picture.toHtmlEscaped())
                  .arg(qRound(size.width()))
                  .arg(qRound(size.height()));
    } else if (name == "note"_L1 || name == "annotation"_L1) {
      xml_.skipCurrentElement();
      --depth;
    }
  }
  QString css = own.run.css();
  BlockSpace space{
      .before = own.before.value_or(0), .after = own.after.value_or(0), .left = own.left.value_or(0)};
  if (listLevel_ > 0) {
    space.left = kListIndent * listLevel_;
    if (std::exchange(startsItem_, false)) {
      space.indent = -kListIndent;
      text.prepend(u"•&nbsp;&nbsp;&nbsp;"_s);
    }
  }
  css += space.css();
  if (own.startsPage) css += u"page-break-before:always;"_s;
  return u"<p style=\""_s + css + u'"' +
         (own.alignment.isEmpty() ? QString() : u" align=\""_s + own.alignment.toHtmlEscaped() + u'"') +
         u'>' + (text.isEmpty() ? u"&nbsp;"_s : text) + u"</p>"_s;
}

QString OpenDocumentReader::readTable() {
  QString html =
      u"<table border=\"1\" cellspacing=\"0\" cellpadding=\"4\" width=\"100%\" style=\"border-collapse:collapse\">"_s;
  int depth = 1;
  while (!xml_.atEnd() && depth > 0) {
    xml_.readNext();
    if (xml_.isEndElement()) {
      if (xml_.name() == "table-row"_L1) html += u"</tr>"_s;
      --depth;
    }
    if (!xml_.isStartElement()) continue;
    ++depth;
    if (xml_.name() == "table-row"_L1) html += u"<tr>"_s;
    if (xml_.name() == "table-cell"_L1) {
      html +=
          u"<td colspan=\"%1\">"_s.arg(std::clamp(value(xml_, "number-columns-spanned"_L1).toInt(), 1, 60)) +
          readTexts({}) + u"</td>"_s;
      --depth;
    }
  }
  return html + u"</table>"_s;
}

}  // namespace peek
