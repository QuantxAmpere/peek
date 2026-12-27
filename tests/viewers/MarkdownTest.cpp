#include <QFontDatabase>
#include <catch2/catch_test_macros.hpp>

#include "viewers/markdown/MarkdownLayouter.hpp"
#include "viewers/markdown/MarkdownParser.hpp"

using namespace peek;
using Kind = MarkdownBlock::Kind;
using Qt::StringLiterals::operator""_s;

namespace {

// The part of a text with a format, "" if nothing has it.
QString formatted(const MarkdownText& text, bool MarkdownFormat::* what) {
  QString result;
  for (const MarkdownRun& run : text.runs) {
    if (run.format.*what) result += text.text.sliced(run.start, run.length);
  }
  return result;
}

FlowLayout lay(const QByteArray& text, MarkdownView view = {}) {
  MarkdownLayouter layouter(
      TextLayouter(QFont(), QFont(), Palette()), std::move(view),
      [](const QString& source) { return source == u"there.png"_s ? QSizeF(400, 200) : QSizeF(); });
  return layouter.lay(parseMarkdown(text), {});
}

int countTexts(const FlowLayout& layout) {
  return static_cast<int>(std::ranges::count_if(layout.fragments, [](const FlowFragment& each) {
    return std::holds_alternative<FlowText>(each.what);
  }));
}

}  // namespace

TEST_CASE("Blocks of Markdown") {
  const auto document =
      parseMarkdown("# Title\n\ntext\nmore\n\n- a\n- b\n\n  c\n\n1. x\n\n```cpp\nint a;\n```\n\n---\n");
  REQUIRE(document.children.size() == 6);
  CHECK(document.children[0].kind == Kind::kHeading);
  CHECK(document.children[0].level == 1);
  CHECK(document.children[1].text.text == u"text more"_s);
  const auto& list = document.children[2];
  CHECK(list.kind == Kind::kList);
  CHECK(list.level == -1);
  REQUIRE(list.children.size() == 2);
  CHECK(list.children[0].children[0].text.text == u"a"_s);
  CHECK(list.children[1].children.size() == 2);
  CHECK(document.children[3].level == 1);
  CHECK(document.children[4].label == u"cpp"_s);
  CHECK(document.children[4].text.text == u"int a;\n"_s);
  CHECK(document.children[5].kind == Kind::kRule);
}

TEST_CASE("Styles in a paragraph") {
  const auto document = parseMarkdown("a **b *c*** `d` ~~e~~ [f](g) &eacute; <kbd>h</kbd>H<sub>2</sub>\n");
  const MarkdownText& text = document.children[0].text;
  CHECK(text.text == u"a b c d e f é hH2"_s);
  CHECK(formatted(text, &MarkdownFormat::isBold) == u"b c"_s);
  CHECK(formatted(text, &MarkdownFormat::isItalic) == u"c"_s);
  CHECK(formatted(text, &MarkdownFormat::isCode) == u"d"_s);
  CHECK(formatted(text, &MarkdownFormat::isStruck) == u"e"_s);
  CHECK(formatted(text, &MarkdownFormat::isKey) == u"h"_s);
  CHECK(std::ranges::count(text.runs, u"g"_s, [](const MarkdownRun& run) { return run.format.link; }) == 1);
}

TEST_CASE("Notes, tasks and tables") {
  const auto document =
      parseMarkdown("> [!WARNING]\n> Careful.\n\n- [x] a\n- [ ] b\n\n| a | b |\n|:-:|--:|\n| 1 | 2 |\n");
  CHECK(document.children[0].label == u"warning"_s);
  CHECK(document.children[0].children[0].text.text == u"Careful."_s);
  CHECK(document.children[1].children[0].level == 1);
  CHECK(document.children[1].children[1].level == 0);
  const auto& table = document.children[2];
  REQUIRE(table.children.size() == 2);
  CHECK(table.children[1].children[0].alignment == Qt::AlignHCenter);
  CHECK(table.children[1].children[1].alignment == Qt::AlignRight);
}

TEST_CASE("HTML in Markdown") {
  const auto document = parseMarkdown(
      "<h1 align=\"center\">Name</h1>\n<p align=\"center\">\n<a href=\"x\"><img src=\"a.png\" alt=\"A\" "
      "width=\"50\"></a>\n</p>\n\n"
      "<!-- nothing -->\n\n<details>\n<summary>More</summary>\n\ninside "
      "**bold**\n\n</details>\n\nafter<br>break\n");
  REQUIRE(document.children.size() == 4);
  CHECK(document.children[0].kind == Kind::kHeading);
  CHECK(document.children[0].alignment == Qt::AlignHCenter);
  CHECK(document.children[0].text.text == u"Name"_s);
  REQUIRE(document.children[1].text.pictures.size() == 1);
  const auto& picture = document.children[1].text.pictures[0];
  CHECK(picture.source == u"a.png"_s);
  CHECK(picture.width == 50);
  CHECK(picture.link == u"x"_s);
  const auto& details = document.children[2];
  CHECK(details.kind == Kind::kDetails);
  REQUIRE(details.children.size() == 2);
  CHECK(details.children[0].text.text == u"More"_s);
  CHECK(details.children[1].text.text == u"inside bold"_s);
  CHECK(document.children[3].alignment == Qt::AlignLeft);
  CHECK(document.children[3].text.text == u"after\u2028break"_s);
}

TEST_CASE("HTML that nobody has closed") {
  CHECK(parseMarkdown("<details><summary>a\n\n- b\n\n</div></b></b>\n\nc\n").children.size() == 1);
  CHECK(parseMarkdown("<img src='x\n").children.size() <= 1);
  CHECK_FALSE(parseMarkdown("a < b & c &nothing; d\n").children.empty());
}

TEST_CASE("Settings in front of the text") {
  const auto simple = parseMarkdown("---\ntitle: A\ndate: 2026\n---\ntext\n");
  REQUIRE(simple.children.size() == 2);
  CHECK(simple.children[0].kind == Kind::kTable);
  CHECK(simple.children[0].children[1].children[1].text.text == u"2026"_s);
  const auto nested = parseMarkdown("---\na:\n  - b\n---\ntext\n");
  CHECK(nested.children[0].kind == Kind::kCode);
  CHECK(parseMarkdown("---\n\ntext\n").children[0].kind == Kind::kRule);
}

TEST_CASE("A document gets its places") {
  const FlowLayout layout =
      lay("# A\n\ntext [b](#c)\n\n# A\n\n![x](there.png)\n\n![x](https://example.org/x.png)\n");
  CHECK(layout.anchors.contains(u"a"_s));
  CHECK(layout.anchors.value(u"a-1"_s) > layout.anchors.value(u"a"_s));
  REQUIRE(layout.links.size() == 1);
  CHECK(layout.links[0].target == u"#c"_s);
  CHECK(layout.landmarks.size() == 5);
  int pictures = 0;
  for (const FlowFragment& each : layout.fragments) {
    if (std::holds_alternative<FlowPicture>(each.what)) {
      ++pictures;
      CHECK(each.area.size() == QSizeF(400, 200));
    }
  }
  CHECK(pictures == 1);
}

TEST_CASE("Details open and close") {
  const QByteArray text = "<details><summary>a</summary>\n\nb\n\n</details>\n";
  const FlowLayout closed = lay(text);
  const FlowLayout open = lay(text, {.width = 820, .scale = 1, .toggled = {0}});
  CHECK(countTexts(closed) == 2);
  CHECK(countTexts(open) == 3);
  CHECK(open.height > closed.height);
  REQUIRE(closed.links.size() == 1);
  CHECK(closed.links[0].target == u"details:0"_s);
}

TEST_CASE("Tables stay in the column") {
  QByteArray words = "word";
  for (int i = 0; i < 60; ++i)
    words += " word";
  const FlowLayout layout =
      lay("| a | b |\n|---|---|\n| 1 | " + words + " |\n", {.width = 400, .scale = 1, .toggled = {}});
  for (const FlowFragment& each : layout.fragments)
    CHECK(each.area.right() <= 401);
}
