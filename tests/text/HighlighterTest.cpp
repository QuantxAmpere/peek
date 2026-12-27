#include "text/Highlighter.hpp"

#include <catch2/catch_test_macros.hpp>
#include <map>

using namespace peek;

namespace {

// The style at every place where one of the words begins.
std::map<QByteArray, TextStyle> styles(const char* language, const QByteArray& text,
                                       const std::vector<QByteArray>& words) {
  const auto file = std::make_shared<const TextFile>(text);
  const auto tree = SyntaxTree::parse(file, language, {});
  REQUIRE(tree);
  const LineSpans lines = tree->spans(0, file->lineCount());
  std::map<QByteArray, TextStyle> found;
  for (const QByteArray& word : words) {
    found[word] = {.ink = Ink::kCodeText};
    for (std::size_t i = 0; i < lines.size(); ++i) {
      const qsizetype at = file->line(static_cast<qint64>(i)).indexOf(word);
      if (at < 0) continue;
      for (const ByteSpan& span : lines[i]) {
        if (span.start <= at && at < span.start + span.length) found[word] = span.style;
      }
      break;
    }
  }
  return found;
}

const TextStyle kComment{.ink = codeInk(8), .isItalic = true};
const TextStyle kString{.ink = codeInk(2)};
const TextStyle kNumber{.ink = codeInk(5)};
const TextStyle kKeyword{.ink = codeInk(1)};
const TextStyle kFunction{.ink = codeInk(4)};
const TextStyle kType{.ink = codeInk(3)};

}  // namespace

TEST_CASE("C++, whose query builds on the one of C") {
  auto found = styles("cpp",
                      "// comment\n#include <vector>\nclass Foo {};\nint main() { return MAX_SIZE + 42; }\n"
                      "auto text = \"words\";\n",
                      {"// comment", "class", "Foo", "main", "return", "MAX_SIZE", "42", "\"words", "text"});
  CHECK(found["// comment"] == kComment);
  CHECK(found["class"] == kKeyword);
  CHECK(found["Foo"] == kType);
  CHECK(found["main"] == kFunction);
  CHECK(found["return"] == kKeyword);
  CHECK(found["MAX_SIZE"] == kNumber);  // `lua-match?`
  CHECK(found["42"] == kNumber);
  CHECK(found["\"words"] == kString);
  CHECK(found["text"] == TextStyle{.ink = Ink::kCodeText});
}

TEST_CASE("Languages of other families") {
  auto python = styles("python", "def f(x):\n    return print(\"a\")  # b\n", {"def", "f(", "\"a", "# b"});
  CHECK(python["def"] == kKeyword);
  CHECK(python["f("] == kFunction);
  CHECK(python["\"a"] == kString);
  CHECK(python["# b"] == kComment);
  auto nix = styles("nix", "{ a = 1; b = \"x\"; } # c\n", {"1", "\"x", "# c"});
  CHECK(nix["1"] == kNumber);
  CHECK(nix["\"x"] == kString);
  CHECK(nix["# c"] == kComment);
  auto diff = styles("diff", "--- a\n+++ b\n@@ -1 +1 @@\n-old\n+new\n", {"-old", "+new"});
  CHECK(diff["-old"] == kKeyword);
  CHECK(diff["+new"] == kString);
}

TEST_CASE("Languages inside of HTML") {
  auto found = styles(
      "html", "<p>text</p>\n<script>\nreturn 7; // js\n</script>\n<style>\nb { margin: 3px }\n</style>\n",
      {"return", "7", "// js", "3px"});
  CHECK(found["return"] == kKeyword);
  CHECK(found["7"] == kNumber);
  CHECK(found["// js"] == kComment);
  CHECK(found["3px"] == kNumber);
}

TEST_CASE("A part of the lines has the same colors as all of them") {
  QByteArray text = "/* a comment\n";
  for (int i = 0; i < 300; ++i)
    text += "that goes on\n";
  text += "*/ int a = 1;\n";
  const auto file = std::make_shared<const TextFile>(text);
  const auto tree = SyntaxTree::parse(file, "c", {});
  REQUIRE(tree);
  const LineSpans all = tree->spans(0, file->lineCount());
  const LineSpans part = tree->spans(100, 50);
  REQUIRE(part.size() == 50);
  CHECK(part[7] == all[107]);
  CHECK(part[7].front().style == kComment);
  CHECK(tree->spans(290, 100).size() == static_cast<std::size_t>(file->lineCount() - 290));
}

TEST_CASE("No tree for what cannot be read") {
  const auto file = std::make_shared<const TextFile>("text");
  CHECK_FALSE(SyntaxTree::parse(file, "", {}));
  CHECK_FALSE(SyntaxTree::parse(file, "klingon", {}));
}

TEST_CASE("Every packaged query of our languages compiles") {
  for (const char* name : {"bash",  "c",          "cmake", "cpp", "css",        "go",  "html",
                           "java",  "javascript", "json",  "lua", "markdown",   "nix", "python",
                           "qmljs", "rust",       "toml",  "tsx", "typescript", "xml", "yaml"}) {
    INFO(name);
    CHECK(Grammar::find(name) != nullptr);
  }
}
