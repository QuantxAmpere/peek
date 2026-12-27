#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QRegularExpression>
#include <QString>
#include <memory>
#include <optional>
#include <vector>

#include "blocks/Ink.hpp"

struct TSLanguage;
struct TSNode;
struct TSQuery;
struct TSQueryMatch;

namespace peek {

// A query of nvim-treesitter with its predicates, ready to use on any thread.
class SyntaxQuery {
 public:
  struct Pattern;
  struct Word;

  // Null if it does not fit to the language.
  static std::unique_ptr<const SyntaxQuery> compile(const TSLanguage* language, const QByteArray& source,
                                                    const QString& name);
  ~SyntaxQuery();
  Q_DISABLE_COPY_MOVE(SyntaxQuery)

  const TSQuery* get() const { return query_; }

  // Whether the predicates of its pattern agree with a match.
  bool accepts(const TSQueryMatch& match, QByteArrayView text) const;

  int priority(const TSQueryMatch& match) const;
  // By how many bytes a capture starts later and ends earlier than its node.
  std::pair<int, int> offset(const TSQueryMatch& match, unsigned capture) const;
  // What `#set! injection.language` says.
  QByteArray injectedLanguage(const TSQueryMatch& match) const;

  const std::optional<TextStyle>& style(unsigned capture) const { return styles_[capture]; }

  // -1 if there is none of that name.
  int captureNamed(QByteArrayView name) const;

 private:
  SyntaxQuery() = default;

  void readPattern(unsigned index, const QString& name);

  TSQuery* query_ = nullptr;
  std::vector<Pattern> patterns_;
  std::vector<QByteArray> names_;
  std::vector<std::optional<TextStyle>> styles_;  // by capture
};

// A language that tree-sitter can read. Loaded once and kept, because compiling its query takes a while.
class Grammar {
 public:
  // By its name, "cpp" for example. Null if there is none. Only call it in a job.
  static const Grammar* find(const QByteArray& name);

  const TSLanguage* language() const { return language_; }

  const SyntaxQuery& highlights() const { return *highlights_; }

  const SyntaxQuery* injections() const { return injections_.get(); }  // null for most

 private:
  static std::unique_ptr<const Grammar> load(const QByteArray& name);

  const TSLanguage* language_ = nullptr;
  std::unique_ptr<const SyntaxQuery> highlights_;
  std::unique_ptr<const SyntaxQuery> injections_;
};

}  // namespace peek
