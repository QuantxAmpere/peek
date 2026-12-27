#include "text/Grammar.hpp"

#include <dlfcn.h>
#include <tree_sitter/api.h>
#include <QFile>
#include <algorithm>
#include <map>
#include <mutex>
#include <set>
#include <span>
#include <utility>

#include "text/CodeStyle.hpp"
#include "text/LuaPattern.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr int kDefaultPriority = 100;

QByteArray nodeText(TSNode node, QByteArrayView text) {
  const auto from = static_cast<qsizetype>(ts_node_start_byte(node));
  const auto to = static_cast<qsizetype>(ts_node_end_byte(node));
  if (from >= to || to > text.size()) return {};
  return text.sliced(from, to - from).toByteArray();
}

// The query of a language with those that it builds on in front of it.
QByteArray readQuery(const QByteArray& language, const QString& kind, std::set<QByteArray>& seen) {
  if (!seen.insert(language).second) return {};
  QFile file(qEnvironmentVariable("PEEK_GRAMMARS") +
             u"/queries/%1/%2.scm"_s.arg(QString::fromLatin1(language), kind));
  if (!file.open(QIODevice::ReadOnly)) return {};
  const QByteArray own = file.readAll();
  QByteArray all;
  for (const QByteArray& line : own.split('\n')) {
    if (!line.startsWith(';')) break;
    const qsizetype at = line.indexOf("inherits:");
    if (at < 0) continue;
    for (QByteArray base : line.sliced(at + 9).split(',')) {
      base = base.trimmed();
      // In brackets are those that only count for the language itself, which this is.
      if (base.startsWith('(') && base.endsWith(')')) base = base.sliced(1, base.size() - 2);
      all += readQuery(base, kind, seen);
    }
  }
  return all + own + '\n';
}

void warnOnce(const QString& what) {
  static std::mutex mutex;
  static std::set<QString> said;
  const std::scoped_lock lock(mutex);
  if (said.insert(what).second) qWarning("Highlighting: %s", qPrintable(what));
}

}  // namespace

// A part of a sentence like (#eq? @name "value").
struct SyntaxQuery::Word {
  int capture = -1;
  QByteArray text;
};

struct SyntaxQuery::Pattern {
  enum class Test : std::uint8_t { kText, kExpression, kContains, kParent, kAncestor, kNever };

  struct Predicate {
    Test test = Test::kNever;
    bool isNegated = false;
    unsigned capture = 0;
    int otherCapture = -1;  // to compare with, instead of words
    std::vector<QByteArray> words;
    std::vector<QRegularExpression> expressions;
  };

  struct Offset {
    unsigned capture = 0;
    int start = 0;
    int end = 0;
  };

  void readDirective(std::span<const Word> sentence);
  void readPredicate(std::span<const Word> sentence, const QString& name);
  bool holds(const Predicate& predicate, TSNode node, const TSQueryMatch& match, QByteArrayView text) const;

  std::vector<Predicate> predicates;
  std::vector<Offset> offsets;
  int priority = kDefaultPriority;
  QByteArray language;
};

bool SyntaxQuery::Pattern::holds(const Predicate& predicate, TSNode node, const TSQueryMatch& match,
                                 QByteArrayView text) const {
  switch (predicate.test) {
    case Test::kNever:
      return false;
    case Test::kText: {
      const QByteArray own = nodeText(node, text);
      if (predicate.otherCapture < 0) return std::ranges::contains(predicate.words, own);
      return std::ranges::any_of(
          std::span(match.captures, match.capture_count), [&](const TSQueryCapture& each) {
            return std::cmp_equal(each.index, predicate.otherCapture) && nodeText(each.node, text) == own;
          });
    }
    case Test::kExpression: {
      const QString own = QString::fromUtf8(nodeText(node, text));
      return std::ranges::any_of(predicate.expressions,
                                 [&](const QRegularExpression& each) { return each.match(own).hasMatch(); });
    }
    case Test::kContains: {
      const QByteArray own = nodeText(node, text);
      return std::ranges::any_of(predicate.words, [&](const QByteArray& each) { return own.contains(each); });
    }
    case Test::kParent:
    case Test::kAncestor:
      break;
  }
  for (TSNode parent = ts_node_parent(node); !ts_node_is_null(parent); parent = ts_node_parent(parent)) {
    if (std::ranges::contains(predicate.words, QByteArrayView(ts_node_type(parent)))) return true;
    if (predicate.test == Test::kParent) break;
  }
  return false;
}

void SyntaxQuery::Pattern::readDirective(std::span<const Word> sentence) {
  if (sentence.front().text == "set!") {
    const std::size_t key = sentence.size() > 1 && sentence[1].capture >= 0 ? 2 : 1;
    if (sentence.size() <= key + 1) return;
    if (sentence[key].text == "priority") priority = sentence[key + 1].text.toInt();
    if (sentence[key].text == "injection.language") language = sentence[key + 1].text;
  } else if (sentence.front().text == "offset!" && sentence.size() == 6) {
    // Rows would be the first and the third number. No query of a color uses them.
    offsets.push_back({.capture = static_cast<unsigned>(std::max(0, sentence[1].capture)),
                       .start = sentence[3].text.toInt(),
                       .end = sentence[5].text.toInt()});
  }
}

void SyntaxQuery::Pattern::readPredicate(std::span<const Word> sentence, const QString& name) {
  static const std::map<QByteArray, Test> kTests = {{"eq?", Test::kText},
                                                    {"any-of?", Test::kText},
                                                    {"match?", Test::kExpression},
                                                    {"vim-match?", Test::kExpression},
                                                    {"lua-match?", Test::kExpression},
                                                    {"contains?", Test::kContains},
                                                    {"has-parent?", Test::kParent},
                                                    {"has-ancestor?", Test::kAncestor}};
  QByteArray verb = sentence.front().text;
  Predicate predicate;
  if (verb.startsWith("not-")) {
    predicate.isNegated = true;
    verb = verb.sliced(4);
  }
  if (verb.startsWith("any-") && verb != "any-of?") verb = verb.sliced(4);
  if (sentence.size() > 1) predicate.capture = static_cast<unsigned>(std::max(0, sentence[1].capture));
  for (std::size_t i = 2; i < sentence.size(); ++i) {
    if (sentence[i].capture >= 0)
      predicate.otherCapture = sentence[i].capture;
    else
      predicate.words.push_back(sentence[i].text);
  }
  if (const auto test = kTests.find(verb); test != kTests.end()) {
    predicate.test = test->second;
  } else {
    warnOnce(u"%1 uses #%2, which is not known"_s.arg(name, QString::fromUtf8(verb)));
    predicate.isNegated = false;
  }
  if (predicate.test == Test::kExpression) {
    for (const QByteArray& word : predicate.words) {
      const auto expression =
          verb == "lua-match?" ? fromLuaPattern(word) : QRegularExpression(QString::fromUtf8(word));
      if (!expression.isValid())
        warnOnce(u"%1 has the pattern \"%2\", which is not understood"_s.arg(name, QString::fromUtf8(word)));
      expression.optimize();
      predicate.expressions.push_back(expression);
    }
  }
  predicates.push_back(std::move(predicate));
}

SyntaxQuery::~SyntaxQuery() {
  ts_query_delete(query_);
}

std::unique_ptr<const SyntaxQuery> SyntaxQuery::compile(const TSLanguage* language, const QByteArray& source,
                                                        const QString& name) {
  std::uint32_t where = 0;
  TSQueryError error = TSQueryErrorNone;
  std::unique_ptr<SyntaxQuery> query(new SyntaxQuery);
  query->query_ =
      ts_query_new(language, source.constData(), static_cast<std::uint32_t>(source.size()), &where, &error);
  if (query->query_ == nullptr) {
    warnOnce(u"the query of %1 does not fit to its grammar, near \"%2\""_s.arg(
        name, QString::fromUtf8(source.sliced(where, std::min<qsizetype>(40, source.size() - where)))));
    return nullptr;
  }
  for (std::uint32_t i = 0; i < ts_query_capture_count(query->query_); ++i) {
    std::uint32_t length = 0;
    const char* text = ts_query_capture_name_for_id(query->query_, i, &length);
    query->names_.emplace_back(text, static_cast<qsizetype>(length));
    query->styles_.push_back(styleOfCapture(query->names_.back()));
  }
  const std::uint32_t count = ts_query_pattern_count(query->query_);
  query->patterns_.resize(count);
  for (std::uint32_t i = 0; i < count; ++i)
    query->readPattern(i, name);
  return query;
}

void SyntaxQuery::readPattern(unsigned index, const QString& name) {
  std::uint32_t count = 0;
  const TSQueryPredicateStep* steps = ts_query_predicates_for_pattern(query_, index, &count);
  std::vector<Word> words;
  for (const TSQueryPredicateStep& step : std::span(steps, count)) {
    if (step.type == TSQueryPredicateStepTypeCapture) {
      words.push_back({.capture = static_cast<int>(step.value_id), .text = {}});
    } else if (step.type == TSQueryPredicateStepTypeString) {
      std::uint32_t length = 0;
      const char* value = ts_query_string_value_for_id(query_, step.value_id, &length);
      words.push_back({.text = QByteArray(value, static_cast<qsizetype>(length))});
    } else if (const auto sentence = std::exchange(words, {}); !sentence.empty()) {
      if (sentence.front().text.endsWith('!'))
        patterns_[index].readDirective(sentence);
      else
        patterns_[index].readPredicate(sentence, name);
    }
  }
}

bool SyntaxQuery::accepts(const TSQueryMatch& match, QByteArrayView text) const {
  const Pattern& pattern = patterns_[match.pattern_index];
  const std::span captures(match.captures, match.capture_count);
  return std::ranges::all_of(pattern.predicates, [&](const Pattern::Predicate& predicate) {
    return std::ranges::all_of(captures, [&](const TSQueryCapture& capture) {
      return capture.index != predicate.capture ||
             pattern.holds(predicate, capture.node, match, text) != predicate.isNegated;
    });
  });
}

int SyntaxQuery::priority(const TSQueryMatch& match) const {
  return patterns_[match.pattern_index].priority;
}

std::pair<int, int> SyntaxQuery::offset(const TSQueryMatch& match, unsigned capture) const {
  for (const Pattern::Offset& offset : patterns_[match.pattern_index].offsets) {
    if (offset.capture == capture) return {offset.start, offset.end};
  }
  return {0, 0};
}

QByteArray SyntaxQuery::injectedLanguage(const TSQueryMatch& match) const {
  return patterns_[match.pattern_index].language;
}

int SyntaxQuery::captureNamed(QByteArrayView name) const {
  const auto found = std::ranges::find(names_, name);
  return found == names_.end() ? -1 : static_cast<int>(found - names_.begin());
}

const Grammar* Grammar::find(const QByteArray& name) {
  static std::mutex mutex;
  static std::map<QByteArray, std::unique_ptr<const Grammar>> loaded;
  if (name.isEmpty()) return nullptr;
  const std::scoped_lock lock(mutex);
  const auto known = loaded.find(name);
  if (known != loaded.end()) return known->second.get();
  return (loaded[name] = load(name)).get();
}

std::unique_ptr<const Grammar> Grammar::load(const QByteArray& name) {
  const QByteArray path = qgetenv("PEEK_GRAMMARS") + "/parser/" + name + ".so";
  // Never closed: the trees point into it.
  void* library = dlopen(path.constData(), RTLD_NOW | RTLD_LOCAL);
  if (library == nullptr) {
    if (QFile::exists(QFile::decodeName(path))) warnOnce(QString::fromUtf8(dlerror()));
    return nullptr;
  }
  using Function = const TSLanguage* (*)();
  const auto function =
      reinterpret_cast<Function>(dlsym(library, QByteArray("tree_sitter_" + name).constData()));
  if (function == nullptr) return nullptr;
  auto grammar = std::make_unique<Grammar>();
  grammar->language_ = function();
  const QString readable = QString::fromLatin1(name);
  std::set<QByteArray> seen;
  grammar->highlights_ =
      SyntaxQuery::compile(grammar->language_, readQuery(name, u"highlights"_s, seen), readable);
  if (!grammar->highlights_) return nullptr;
  // Languages inside of languages, where most of the file would have no color without.
  static const std::set<QByteArray> kMixed = {"html", "vue", "svelte"};
  if (kMixed.contains(name)) {
    seen.clear();
    grammar->injections_ =
        SyntaxQuery::compile(grammar->language_, readQuery(name, u"injections"_s, seen), readable);
  }
  return grammar;
}

}  // namespace peek
