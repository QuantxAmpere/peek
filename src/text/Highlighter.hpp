#pragma once

#include <QByteArray>
#include <memory>
#include <stop_token>
#include <vector>

#include "blocks/Ink.hpp"
#include "text/Grammar.hpp"
#include "text/TextFile.hpp"

struct TSTree;

namespace peek {

// Like TextSpan, but counts in bytes of the line.
struct ByteSpan {
  int start = 0;
  int length = 0;
  TextStyle style;

  bool operator==(const ByteSpan&) const = default;
};

using LineSpans = std::vector<std::vector<ByteSpan>>;  // by line

// What tree-sitter has understood of a text. Knows the colors of any lines of it. Used by one job at a time.
class SyntaxTree {
 public:
  static constexpr qint64 kMost = qint64{5} * 1024 * 1024;  // bytes of a text

  // Null if the language is not known, the text is too long, or nobody wants it any more.
  static std::shared_ptr<const SyntaxTree> parse(std::shared_ptr<const TextFile> file,
                                                 const QByteArray& language, const std::stop_token& stop);
  ~SyntaxTree();
  Q_DISABLE_COPY_MOVE(SyntaxTree)

  LineSpans spans(qint64 firstLine, qint64 count) const;

 private:
  struct Part {
    const Grammar* grammar = nullptr;
    TSTree* tree = nullptr;
  };

  explicit SyntaxTree(std::shared_ptr<const TextFile> file) : file_(std::move(file)) {}

  void parseInjections(const std::stop_token& stop);

  std::shared_ptr<const TextFile> file_;
  std::vector<Part> parts_;  // the text itself, then what is in it
};

}  // namespace peek
