#include <QFile>
#include <QTemporaryDir>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "Zip.hpp"
#include "viewers/office/Draft.hpp"
#include "viewers/office/RunLook.hpp"

using namespace peek;
using Catch::Approx;
using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

namespace {

Result<Draft> read(const QString& suffix, const std::vector<ZipEntry>& entries) {
  const QTemporaryDir folder;
  const QByteArray path = QFile::encodeName(folder.filePath(u"test"_s));
  writeZip(path, entries);
  return Draft::read(path, suffix, {});
}

QByteArray relations(const QByteArray& inside) {
  return "<Relationships>" + inside + "</Relationships>";
}

Result<Draft> word(const QByteArray& body, const QByteArray& styles = {}, const QByteArray& numbering = {}) {
  return read(u"docx"_s, {{"word/document.xml", R"(<w:document xmlns:w="w" xmlns:a="a" xmlns:r="r" xmlns:wp="wp" xmlns:mc="mc">)"
                                                "<w:body>" +
                                                    body + "</w:body></w:document>"},
                          {"word/styles.xml", R"(<w:styles xmlns:w="w">)" + styles + "</w:styles>"},
                          {"word/numbering.xml", R"(<w:numbering xmlns:w="w">)" + numbering + "</w:numbering>"},
                          {"word/_rels/document.xml.rels", relations(R"(<Relationship Id="p" Target="media/a.png"/>)")},
                          {"word/media/a.png", "a picture"}});
}

}  // namespace

TEST_CASE("Word: looks come from the style, what it is based on, and the text itself") {
  const auto draft = word(R"(<w:p><w:pPr><w:pStyle w:val="H"/><w:jc w:val="center"/></w:pPr><w:r><w:t>Title</w:t></w:r></w:p>)"
                          R"(<w:p><w:r><w:rPr><w:b/><w:i w:val="0"/><w:color w:val="FF0000"/></w:rPr><w:t>a &lt; b</w:t></w:r></w:p>)",
                          R"(<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii="Carlito"/><w:sz w:val="22"/></w:rPr></w:rPrDefault></w:docDefaults>)"
                          R"(<w:style w:type="paragraph" w:styleId="B"><w:pPr><w:spacing w:before="240"/></w:pPr><w:rPr><w:b/></w:rPr></w:style>)"
                          R"(<w:style w:type="paragraph" w:styleId="H"><w:basedOn w:val="B"/><w:rPr><w:sz w:val="40"/></w:rPr></w:style>)");
  REQUIRE(draft);
  CHECK(draft->html.contains(R"(<p align="center" style="font-size:20pt;font-weight:bold;font-family:'Carlito';margin-top:16px;margin-bottom:0px;margin-left:0px;margin-right:0px;">Title</p>)"_L1));
  CHECK(draft->html.contains(R"(<span style="font-weight:bold;font-style:normal;color:#FF0000;">a &lt; b</span>)"_L1));
}

TEST_CASE("Word: lists count, and begin anew below another item") {
  const auto item = [](int level, const char* text) -> QByteArray { return R"(<w:p><w:pPr><w:numPr><w:ilvl w:val=")" + QByteArray::number(level) + R"("/><w:numId w:val="7"/></w:numPr></w:pPr><w:r><w:t>)" + text + "</w:t></w:r></w:p>"; };
  const auto draft = word(item(0, "one") + item(1, "deep") + item(1, "deeper") + item(0, "two") + item(1, "again"), {},
                          R"(<w:abstractNum w:abstractNumId="3"><w:lvl w:ilvl="0"><w:start w:val="1"/><w:numFmt w:val="decimal"/><w:lvlText w:val="%1."/></w:lvl>)"
                          R"x(<w:lvl w:ilvl="1"><w:start w:val="1"/><w:numFmt w:val="lowerLetter"/><w:lvlText w:val="%1%2)"/></w:lvl></w:abstractNum>)x"
                          R"(<w:num w:numId="7"><w:abstractNumId w:val="3"/></w:num>)");
  REQUIRE(draft);
  qsizetype at = 0;
  for (const auto& expected : {"1.&nbsp;&nbsp;&nbsp;one"_L1, "1a)&nbsp;&nbsp;&nbsp;deep"_L1, "1b)&nbsp;&nbsp;&nbsp;deeper"_L1, "2.&nbsp;&nbsp;&nbsp;two"_L1, "2a)&nbsp;&nbsp;&nbsp;again"_L1}) {
    INFO(expected.data());
    at = draft->html.indexOf(expected, at);
    REQUIRE(at >= 0);
  }
}

TEST_CASE("Word: tables, pictures and page breaks") {
  const auto draft = word(R"(<w:tbl><w:tr><w:tc><w:tcPr><w:gridSpan w:val="2"/><w:shd w:fill="EEEEEE"/></w:tcPr><w:p><w:r><w:t>wide</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)"
                          R"(<w:p><w:r><w:drawing><wp:extent cx="952500" cy="476250"/><a:blip r:embed="p"/></w:drawing><w:br w:type="page"/></w:r></w:p>)"
                          R"(<w:p><w:del><w:r><w:t>deleted</w:t></w:r></w:del><mc:AlternateContent><mc:Fallback><w:r><w:t>twice</w:t></w:r></mc:Fallback></mc:AlternateContent><w:r><w:t>next page</w:t></w:r></w:p>)"
                          R"(<w:sectPr><w:pgSz w:w="8000" w:h="6000"/><w:pgMar w:left="400" w:top="200" w:right="600" w:bottom="800"/></w:sectPr>)");
  REQUIRE(draft);
  CHECK(draft->html.contains(R"(<td colspan="2" bgcolor="#EEEEEE">)"_L1));
  CHECK(draft->html.contains(R"(<img src="word/media/a.png" width="100" height="50"/>)"_L1));
  CHECK(draft->pictures.value(u"word/media/a.png"_s) == "a picture");
  CHECK(draft->html.contains("page-break-before:always;\">next page"_L1));
  CHECK_FALSE(draft->html.contains("deleted"_L1));
  CHECK(draft->page == QSizeF(400, 300));
  CHECK(draft->margins == QMarginsF(20, 10, 30, 40));
}

TEST_CASE("Word: long texts are cut, nonsense is an error") {
  const auto draft = word(QByteArray(R"(<w:p><w:r><w:t>some words</w:t></w:r></w:p>)").repeated(20'000));
  REQUIRE(draft);
  CHECK(draft->html.size() < Draft::kMostText + 1000);
  CHECK_FALSE(read(u"docx"_s, {{"other.xml", "<a/>"}}));
  CHECK_FALSE(word("<w:p><w:r>").value_or(Draft()).html.contains("null"_L1));
}

TEST_CASE("PowerPoint: boxes without a place get the one of the layout") {
  const auto place = [](int x, int y, int width, int height) -> QByteArray {
    const auto points = [](int number) { return QByteArray::number(number * 12700); };
    return "<a:xfrm><a:off x=\"" + points(x) + "\" y=\"" + points(y) + "\"/><a:ext cx=\"" + points(width) + "\" cy=\"" + points(height) + "\"/></a:xfrm>";
  };
  const auto shape = [](const QByteArray& placeholder, const QByteArray& where, const QByteArray& text) -> QByteArray {
    return "<p:sp><p:nvPr>" + placeholder + "</p:nvPr><p:spPr>" + where + "</p:spPr><p:txBody><a:p><a:r><a:t>" + text + "</a:t></a:r></a:p></p:txBody></p:sp>";
  };
  const QByteArray open = R"(<p:sld xmlns:p="p" xmlns:a="a" xmlns:r="r">)";
  const auto draft = read(u"pptx"_s, {{"ppt/presentation.xml", R"(<p:presentation xmlns:p="p" xmlns:r="r"><p:sldIdLst><p:sldId r:id="s2"/><p:sldId r:id="s1"/></p:sldIdLst><p:sldSz cx="9144000" cy="5143500"/></p:presentation>)"},
                                      {"ppt/_rels/presentation.xml.rels", relations(R"(<Relationship Id="s1" Target="slides/slide1.xml"/><Relationship Id="s2" Target="/ppt/slides/slide2.xml"/>)")},
                                      {"ppt/slides/slide1.xml", open + "</p:sld>"},
                                      {"ppt/slides/slide2.xml", open + shape(R"(<p:ph type="title"/>)", {}, "Hello") + shape(R"(<p:ph idx="1"/>)", place(1, 2, 3, 4), "World") + shape(R"(<p:ph type="dt"/>)", {}, "nowhere") + "</p:sld>"},
                                      {"ppt/slides/_rels/slide2.xml.rels", relations(R"(<Relationship Id="l" Target="../slideLayouts/a.xml"/>)")},
                                      {"ppt/slideLayouts/a.xml", open + shape(R"(<p:ph type="title"/>)", place(10, 20, 300, 40), "Click here") + "</p:sld>"}});
  REQUIRE(draft);
  CHECK(draft->page == QSizeF(720, 405));
  REQUIRE(draft->slides.size() == 2);
  REQUIRE(draft->slides[0].size() == 2);
  CHECK(draft->slides[0][0].area == QRectF(10, 20, 300, 40));
  CHECK(draft->slides[0][0].html.contains("Hello"_L1));
  CHECK(draft->slides[0][1].area == QRectF(1, 2, 3, 4));
  CHECK(draft->slides[1].empty());
}

TEST_CASE("OpenDocument: texts and slides") {
  const QByteArray open = R"(<office:document xmlns:office="o" xmlns:style="s" xmlns:text="t" xmlns:draw="d" xmlns:svg="v" xmlns:fo="f" xmlns:table="b"><office:automatic-styles>)"
                          R"(<style:page-layout-properties fo:page-width="10cm" fo:page-height="20cm" fo:margin="1cm"/><style:style style:name="B" style:family="text"><style:text-properties fo:font-weight="bold"/></style:style>)"
                          "</office:automatic-styles><office:body>";
  const auto text = read(
      u"odt"_s,
      {{"content.xml",
        open +
            R"(<office:text><text:p>plain <text:span text:style-name="B">bold<text:s text:c="2"/></text:span> after</text:p>)"
            R"(<text:list><text:list-item><text:p>item</text:p><text:list><text:list-item><text:p>inner</text:p></text:list-item></text:list></text:list-item></text:list>)"
            R"(<table:table><table:table-column/><table:table-row><table:table-cell table:number-columns-spanned="2"><text:p>cell</text:p></table:table-cell></table:table-row></table:table><text:p>end</text:p></office:text></office:body></office:document>)"}});
  REQUIRE(text);
  CHECK(text->html.contains(R"(plain <span style="font-weight:bold;">bold</span>&nbsp;&nbsp; after)"_L1));
  CHECK(text->html.contains(u"•&nbsp;&nbsp;&nbsp;inner"_s));
  CHECK(text->html.contains(R"(<td colspan="2"><p)"_L1));
  CHECK(text->html.contains("end</p>"_L1));
  CHECK(text->page.width() == Approx(283.46).margin(0.01));

  const auto slides = read(
      u"odp"_s,
      {{"content.xml",
        open +
            R"(<office:presentation><draw:page><draw:frame svg:x="1in" svg:y="0.5in" svg:width="72pt" svg:height="1in"><draw:text-box><text:p>box</text:p></draw:text-box></draw:frame></draw:page><draw:page/></office:presentation></office:body></office:document>)"}});
  REQUIRE(slides);
  REQUIRE(slides->slides.size() == 2);
  REQUIRE(slides->slides[0].size() == 1);
  CHECK(slides->slides[0][0].area == QRectF(72, 36, 72, 72));
  CHECK(slides->slides[0][0].html.contains("box"_L1));
}

TEST_CASE("Drafts become PDF files") {
  const QTemporaryDir folder;
  Draft draft;
  draft.html = u"<p>text</p>"_s.repeated(200);
  const QString path = folder.filePath(u"a.pdf"_s);
  REQUIRE(draft.write(path));
  QFile file(path);
  REQUIRE(file.open(QIODevice::ReadOnly));
  CHECK(file.read(5) == "%PDF-");
  CHECK_FALSE(draft.write(folder.filePath(u"missing/a.pdf"_s)));
}
