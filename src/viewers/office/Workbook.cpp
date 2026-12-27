#include "viewers/office/Workbook.hpp"

#include <QXmlStreamReader>

#include "viewers/office/SheetStyles.hpp"
#include "viewers/office/ZipParts.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr auto kBook = "xl/workbook.xml";

void readBook(const ZipParts& parts, Workbook& book) {
  const auto targets = parts.relations(kBook);
  QXmlStreamReader xml(parts.find(kBook));
  int active = 0;
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement) continue;
    const QXmlStreamAttributes attributes = xml.attributes();
    if (xml.name() == "workbookPr"_L1) {
      const auto is1904 = attributes.value("date1904"_L1);
      book.is1904 = is1904 == "1"_L1 || is1904 == "true"_L1;
    }
    if (xml.name() == "workbookView"_L1) active = attributes.value("activeTab"_L1).toInt();
    if (xml.name() != "sheet"_L1) continue;
    const auto state = attributes.value("state"_L1);
    const QByteArray part = targets.value(attributes.value("r:id"_L1).toString());
    const bool isActive = active-- == 0;
    // Sheets that are nothing but a chart have no cells.
    if ((!state.isEmpty() && state != "visible"_L1) || !part.startsWith("xl/worksheets/")) continue;
    if (isActive) book.active = static_cast<int>(book.sheets.size());
    book.sheets.push_back({.name = attributes.value("name"_L1).toString(), .part = part});
  }
}

void readStrings(const QByteArray& data, std::vector<QString>& strings) {
  QXmlStreamReader xml(data);
  while (!xml.atEnd()) {
    if (xml.readNext() != QXmlStreamReader::StartElement) continue;
    if (xml.name() == "si"_L1) strings.emplace_back();
    // How something is pronounced is not a part of the text.
    if (xml.name() == "rPh"_L1) xml.skipCurrentElement();
    if (xml.name() == "t"_L1 && !strings.empty()) strings.back() += xml.readElementText();
  }
}

}  // namespace

Result<std::shared_ptr<const Workbook>> Workbook::read(const QByteArray& path, const std::stop_token& stop) {
  const auto parts = ZipParts::read(
      path,
      [](const QByteArray& name) {
        return name == kBook || name == ZipParts::relationsOf(kBook) || name == "xl/sharedStrings.xml" ||
               name == "xl/styles.xml" || name.startsWith("xl/theme/theme1.xml");
      },
      stop);
  if (!parts) return std::unexpected(parts.error());
  auto book = std::make_shared<Workbook>();
  book->path = path;
  readBook(*parts, *book);
  if (book->sheets.empty())
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = u"There is no sheet in it."_s});
  readStrings(parts->find("xl/sharedStrings.xml"), book->strings);
  SheetStyles::read(parts->find("xl/styles.xml"), parts->find("xl/theme/theme1.xml"), *book);
  return book;
}

const SheetStyle& Workbook::style(std::size_t index) const {
  static const SheetStyle kPlain;
  return index < styles.size() ? styles[index] : kPlain;
}

}  // namespace peek
