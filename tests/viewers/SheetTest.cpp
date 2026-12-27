#include <QFile>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>

#include "Zip.hpp"
#include "viewers/office/Sheet.hpp"
#include "viewers/office/SheetContent.hpp"
#include "viewers/office/SheetReader.hpp"
#include "viewers/office/SheetStyles.hpp"

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

constexpr auto kStyles = R"(<styleSheet><numFmts><numFmt numFmtId="164" formatCode="0.0&quot; m&quot;"/></numFmts>)"
                         R"(<fonts><font/><font><b/><color rgb="00FF0000"/></font></fonts>)"
                         R"(<fills><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="solid"><fgColor theme="4" tint="0.5"/></patternFill></fill></fills>)"
                         R"(<cellStyleXfs><xf numFmtId="9"/></cellStyleXfs>)"
                         R"(<cellXfs><xf numFmtId="0"/><xf numFmtId="164" fontId="1" fillId="1"><alignment horizontal="center"/></xf><xf numFmtId="14"/></cellXfs></styleSheet>)";
constexpr auto kTheme = R"(<a:theme xmlns:a="a"><a:clrScheme><a:dk1><a:sysClr val="windowText" lastClr="000000"/></a:dk1><a:lt1><a:srgbClr val="FFFFFF"/></a:lt1>)"
                        R"(<a:dk2><a:srgbClr val="111111"/></a:dk2><a:lt2><a:srgbClr val="EEEEEE"/></a:lt2><a:accent1><a:srgbClr val="0000FF"/></a:accent1></a:clrScheme></a:theme>)";

// A book with one visible sheet, which has this inside.
std::shared_ptr<const Sheet> read(const QByteArray& sheet, const std::function<void(std::shared_ptr<const Sheet>)>& publish = [](const auto&) {}) {
  static const QTemporaryDir folder;
  const QByteArray path = QFile::encodeName(folder.filePath(u"test.xlsx"_s));
  writeZip(path, {{"xl/workbook.xml", R"(<workbook xmlns:r="r"><workbookPr date1904="1"/><bookViews><workbookView activeTab="1"/></bookViews><sheets>)"
                                      R"(<sheet name="Hidden" state="hidden" r:id="h"/><sheet name="Seen" r:id="s"/></sheets></workbook>)"},
                  {"xl/_rels/workbook.xml.rels", R"(<Relationships><Relationship Id="s" Target="worksheets/a.xml"/><Relationship Id="h" Target="worksheets/b.xml"/></Relationships>)"},
                  {"xl/sharedStrings.xml", R"(<sst><si><t>one</t></si><si><r><t>two </t></r><r><t>parts</t></r><rPh><t>spoken</t></rPh></si></sst>)"},
                  {"xl/styles.xml", kStyles},
                  {"xl/theme/theme1.xml", kTheme},
                  {"xl/worksheets/a.xml", "<worksheet>" + sheet + "</worksheet>"}});
  const auto book = Workbook::read(path, {});
  REQUIRE(book);
  REQUIRE((*book)->sheets.size() == 1);
  CHECK((*book)->sheets[0].name == u"Seen"_s);
  CHECK((*book)->active == 0);
  const auto result = Sheet::read(*book, 0, {}, publish);
  REQUIRE(result);
  return *result;
}

std::vector<QString> texts(const Sheet& sheet, qint64 row) {
  std::vector<QString> all;
  for (const SheetCell& cell : sheet.row(row))
    all.push_back(sheet.text(cell));
  return all;
}

}  // namespace

TEST_CASE("Names of cells") {
  CHECK(SheetReader::columnOf(u"A1") == 0);
  CHECK(SheetReader::columnOf(u"AB12") == 27);
  CHECK(SheetReader::columnOf(u"XFD1") == 16383);
  CHECK(SheetReader::columnOf(u"ZZZZZZZZZZ1") == -1);
  CHECK(SheetReader::columnOf(u"") == -1);
  CHECK(SheetReader::rowOf(u"AB12") == 12);
  CHECK(SheetReader::rowOf(u"AB") == 0);
}

TEST_CASE("Cells of every kind") {
  const auto sheet = read(R"(<sheetData><row r="1"><c r="A1" t="s"><v>1</v></c><c r="B1" s="1"><v>2.5</v></c><c r="C1" t="b"><v>1</v></c><c r="D1" t="e"><v>#N/A</v></c>)"
                          R"(<c r="E1" t="str"><f>A1</f><v>result</v></c><c r="F1" t="inlineStr"><is><r><t>in</t></r><r><t>side</t></r></is></c><c r="G1" s="2"><v>0</v></c><c r="H1"/></row>)"
                          R"(<row r="3"><c><v>7</v></c><c><v>8</v></c></row><row r="9" s="1"/></sheetData>)");
  CHECK(sheet->rowCount() == 3);
  CHECK(sheet->columns == 7);
  CHECK(texts(*sheet, 0) == std::vector<QString>{u"two parts"_s, u"2.5 m"_s, u"TRUE"_s, u"#N/A"_s, u"result"_s, u"inside"_s, u"1904-01-01"_s});
  CHECK(sheet->row(1).empty());
  CHECK(texts(*sheet, 2) == std::vector<QString>{u"7"_s, u"8"_s});
  CHECK(sheet->row(2)[1].column == 1);
  CHECK(sheet->row(5).empty());

  const SheetStyle& style = sheet->book->style(1);
  CHECK(style.isBold);
  CHECK(style.ink == QColor(255, 0, 0));
  CHECK(style.alignment == Qt::AlignHCenter);
  CHECK(style.fill.blue() == 255);
  CHECK(std::abs(style.fill.red() - 128) < 3);
  CHECK_FALSE(sheet->book->style(99).fill.isValid());
}

TEST_CASE("Hidden rows and columns, frozen rows and merged cells") {
  const auto sheet = read(R"(<sheetViews><sheetView><pane ySplit="1" topLeftCell="A2" state="frozen"/></sheetView></sheetViews><cols><col min="2" max="2" width="20" hidden="1"/><col min="3" max="3" width="30"/></cols>)"
                          R"(<sheetData><row r="1"><c r="A1" t="s"><v>0</v></c><c r="D1"><v>1</v></c></row><row r="2" hidden="1"><c r="A2"><v>5</v></c></row><row r="4"><c r="A4"><v>4</v></c></row></sheetData>)"
                          R"(<mergeCells><mergeCell ref="A1:C1"/><mergeCell ref="A2:A9"/></mergeCells><drawing/>)");
  REQUIRE(sheet->rowCount() == 3);
  CHECK(sheet->numberOf(0) == 1);
  CHECK(sheet->numberOf(1) == 3);
  CHECK(sheet->numberOf(2) == 4);
  CHECK(sheet->frozen == 1);
  CHECK(sheet->merged.size() == 1);
  CHECK(sheet->merged.value(Sheet::key(1, 0)) == 3);
  CHECK(sheet->hasPictures);

  SheetContent content;
  const auto widths = SheetContent::widthsOf(*sheet, QFont());
  REQUIRE(widths.size() == 4);
  CHECK(widths[1] < 0);
  CHECK(widths[2] > widths[3]);
  content.setSheet(sheet, widths);
  CHECK(content.count() == 2);
  CHECK(content.numberOf(1) == 4);
  CHECK(content.header()->count() == 2);
  CHECK(content.title(27) == u"AB"_s);
  std::vector<RowPiece> pieces;
  content.header()->pieces(1, {.right = 5000}, pieces);
  REQUIRE(pieces.size() == 2);
  CHECK(pieces[0].text == u"one"_s);
  // Over the hidden column and up to the end of the third one.
  CHECK(pieces[0].width == content.columnAt(2, 13).first + content.columnAt(2, 13).second);
  CHECK(pieces[1].isRight);
}

TEST_CASE("Texts go on over empty cells, and are seen when only their end is in view") {
  const auto sheet = read(R"(<sheetData><row r="1"><c r="A1" t="s"><v>1</v></c><c r="D1"><v>1</v></c></row></sheetData>)");
  SheetContent content;
  content.setSheet(sheet, {40, 40, 40, 40});
  const auto [x, width] = content.columnAt(2, 13);
  std::vector<RowPiece> pieces;
  content.pieces(0, {.left = x + 5, .right = x + 10}, pieces);
  REQUIRE(pieces.size() == 1);
  CHECK(pieces[0].x == 0);
  CHECK(pieces[0].width == x + width);
}

TEST_CASE("The beginning of a large sheet is there first") {
  QByteArray rows;
  for (int i = 1; i <= 30'000; ++i)
    rows += "<row r=\"" + QByteArray::number(i) + "\"><c><v>" + QByteArray::number(i) + "</v></c></row>";
  static std::vector<qint64> counts;
  counts.clear();
  const auto sheet = read("<sheetData>" + rows + "</sheetData>", [](const auto& beginning) {
    counts.push_back(beginning->rowCount());
    const auto last = beginning->row(beginning->rowCount() - 1);
    REQUIRE(last.size() == 1);
    CHECK(last[0].value == static_cast<double>(beginning->rowCount()));
  });
  CHECK(sheet->rowCount() == 30'000);
  REQUIRE(counts.size() == 2);
  CHECK(counts[0] > 1000);
  CHECK(counts[0] < 30'000);
}

TEST_CASE("Damaged sheets do no harm") {
  CHECK(read("")->rowCount() == 0);
  CHECK(read("<sheetData>")->rowCount() == 0);
  const auto sheet = read(R"(<cols><col min="5" max="2"/><col min="-3" max="99999999" width="1"/></cols><sheetData><row r="99999999"><c r="A1"><v>1</v></c></row>)"
                          R"(<row r="1"><c r="ZZZZZ1" t="s"><v>99</v></c><c t="s"><v>-5</v></c><c s="70000"><v>nan</v></c></row><row r="1"><c r="B1"><v>1</v>)");
  CHECK(sheet->rowCount() >= 1);
  for (qint64 row = 0; row < sheet->rowCount(); ++row)
    texts(*sheet, row);
}

TEST_CASE("Tints make a color lighter and darker") {
  CHECK(SheetStyles::tinted(Qt::red, 0) == QColor(Qt::red));
  CHECK(SheetStyles::tinted(Qt::black, 1) == QColor(Qt::white));
  CHECK(SheetStyles::tinted(Qt::white, -1) == QColor(Qt::black));
}
