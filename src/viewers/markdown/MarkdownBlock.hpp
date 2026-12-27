#pragma once

#include <QByteArray>
#include <QString>
#include <Qt>
#include <cstdint>
#include <vector>

namespace peek {

// How a piece of text in a paragraph looks.
struct MarkdownFormat {
  bool isBold = false;
  bool isItalic = false;
  bool isStruck = false;
  bool isUnderlined = false;
  bool isCode = false;
  bool isKey = false;     // <kbd>
  std::int8_t shift = 0;  // 1 for <sup>, -1 for <sub>
  QString link;

  bool operator==(const MarkdownFormat&) const = default;
};

struct MarkdownRun {
  qsizetype start = 0;
  qsizetype length = 0;
  MarkdownFormat format;
};

struct MarkdownPicture {
  qsizetype position = 0;  // in the text
  QString source;
  QString alternative;  // what is said instead
  double width = 0;     // 0: its own
  QString link;
};

struct MarkdownText {
  QString text;
  std::vector<MarkdownRun> runs;
  std::vector<MarkdownPicture> pictures;

  bool isEmpty() const { return text.trimmed().isEmpty() && pictures.empty(); }
};

// A document is a tree of these.
struct MarkdownBlock {
  enum class Kind : std::uint8_t {
    kDocument,
    kParagraph,
    kHeading,  // level
    kCode,     // language; the text is the code
    kQuote,    // label, if it is a note, a warning or the like
    kList,     // level: the first number, or -1 for dots
    kItem,     // level: -1, or for a task 0 or 1
    kTable,    // of rows
    kRow,      // of cells
    kCell,     // alignment
    kRule,
    kDetails,  // the text is what is always seen; level: its number in the document
  };

  Kind kind = Kind::kDocument;
  int level = 0;
  Qt::Alignment alignment = Qt::AlignLeft;
  QString label;
  MarkdownText text;
  std::vector<MarkdownBlock> children;
};

}  // namespace peek
