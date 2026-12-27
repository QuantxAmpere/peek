#include "text/Highlighter.hpp"

#include <tree_sitter/api.h>
#include <algorithm>
#include <map>
#include <span>
#include <tuple>
#include <utility>

namespace peek {
namespace {

struct DeleteParser {
  void operator()(TSParser* parser) const { ts_parser_delete(parser); }
};

struct DeleteCursor {
  void operator()(TSQueryCursor* cursor) const { ts_query_cursor_delete(cursor); }
};

constexpr std::uint32_t kMostAtOnce = 256;       // matches that tree-sitter follows at the same time
constexpr qint64 kLongest = qint64{512} * 1024;  // bytes that are colored in one go

// Null if it was stopped.
TSTree* parseText(const TSLanguage* language, const QByteArray& text, std::span<const TSRange> ranges,
                  const std::stop_token& stop) {
  const std::unique_ptr<TSParser, DeleteParser> parser(ts_parser_new());
  if (!ts_parser_set_language(parser.get(), language)) return nullptr;  // made by another version
  if (!ranges.empty() &&
      !ts_parser_set_included_ranges(parser.get(), ranges.data(), static_cast<std::uint32_t>(ranges.size())))
    return nullptr;

  struct Source {
    const QByteArray* text;
    const std::stop_token* stop;
  } source{.text = &text, .stop = &stop};

  const TSInput input{
      .payload = &source,
      .read = [](void* payload, std::uint32_t at, TSPoint, std::uint32_t* length) -> const char* {
        const QByteArray& bytes = *static_cast<Source*>(payload)->text;
        const auto size = static_cast<std::uint32_t>(bytes.size());
        *length = at < size ? size - at : 0;
        return at < size ? bytes.constData() + at : "";
      },
      .encoding = TSInputEncodingUTF8,
      .decode = nullptr};
  const TSParseOptions options{.payload = &source, .progress_callback = [](TSParseState* state) {
                                 return static_cast<Source*>(state->payload)->stop->stop_requested();
                               }};
  return ts_parser_parse_with_options(parser.get(), nullptr, input, options);
}

// Calls `use` for every match of a query in a piece of the text whose predicates hold.
template <typename Use>
void eachMatch(const SyntaxQuery& query, TSTree* tree, QByteArrayView text, std::uint32_t from,
               std::uint32_t to, Use use) {
  const std::unique_ptr<TSQueryCursor, DeleteCursor> cursor(ts_query_cursor_new());
  ts_query_cursor_set_match_limit(cursor.get(), kMostAtOnce);
  ts_query_cursor_set_byte_range(cursor.get(), from, to);
  ts_query_cursor_exec(cursor.get(), query.get(), ts_tree_root_node(tree));
  TSQueryMatch match{};
  while (ts_query_cursor_next_match(cursor.get(), &match)) {
    if (query.accepts(match, text)) use(match);
  }
}

struct Stroke {
  int priority;
  std::uint32_t start;
  std::uint32_t end;
  std::uint16_t pattern;
  TextStyle style;
};

}  // namespace

std::shared_ptr<const SyntaxTree> SyntaxTree::parse(std::shared_ptr<const TextFile> file,
                                                    const QByteArray& language, const std::stop_token& stop) {
  if (file->data().size() > kMost) return nullptr;
  const Grammar* grammar = Grammar::find(language);
  if (grammar == nullptr) return nullptr;
  TSTree* root = parseText(grammar->language(), file->data(), {}, stop);
  if (root == nullptr) return nullptr;
  const std::shared_ptr<SyntaxTree> tree(new SyntaxTree(std::move(file)));
  tree->parts_.push_back({.grammar = grammar, .tree = root});
  if (grammar->injections() != nullptr) tree->parseInjections(stop);
  return tree;
}

SyntaxTree::~SyntaxTree() {
  for (const Part& part : parts_)
    ts_tree_delete(part.tree);
}

void SyntaxTree::parseInjections(const std::stop_token& stop) {
  const SyntaxQuery& query = *parts_.front().grammar->injections();
  const int content = query.captureNamed("injection.content");
  const int language = query.captureNamed("injection.language");
  const QByteArray& text = file_->data();
  std::map<QByteArray, std::vector<TSRange>> found;
  eachMatch(query, parts_.front().tree, text, 0, static_cast<std::uint32_t>(text.size()),
            [&](const TSQueryMatch& match) {
              QByteArray name = query.injectedLanguage(match);
              std::vector<TSRange> ranges;
              for (const TSQueryCapture& capture : std::span(match.captures, match.capture_count)) {
                const std::uint32_t start = ts_node_start_byte(capture.node);
                const std::uint32_t end = ts_node_end_byte(capture.node);
                if (std::cmp_equal(capture.index, language)) name = text.sliced(start, end - start).toLower();
                if (std::cmp_equal(capture.index, content) && end > start) {
                  ranges.push_back({.start_point = ts_node_start_point(capture.node),
                                    .end_point = ts_node_end_point(capture.node),
                                    .start_byte = start,
                                    .end_byte = end});
                }
              }
              auto& all = found[name == "ts" ? QByteArray("typescript") : name];
              all.insert(all.end(), ranges.begin(), ranges.end());
            });
  for (auto& [name, ranges] : found) {
    const Grammar* grammar = Grammar::find(name);
    if (grammar == nullptr || stop.stop_requested()) continue;
    std::ranges::sort(ranges, {}, &TSRange::start_byte);
    std::vector<TSRange> apart;  // ranges must not overlap
    for (const TSRange& range : ranges) {
      if (apart.empty() || range.start_byte >= apart.back().end_byte) apart.push_back(range);
    }
    if (TSTree* tree = parseText(grammar->language(), text, apart, stop))
      parts_.push_back({.grammar = grammar, .tree = tree});
  }
}

LineSpans SyntaxTree::spans(qint64 firstLine, qint64 count) const {
  const qint64 lastLine = std::min(firstLine + count, file_->lineCount());
  LineSpans lines(static_cast<std::size_t>(std::max<qint64>(0, lastLine - firstLine)));
  if (lines.empty()) return lines;
  const auto from = static_cast<std::uint32_t>(file_->lineStart(firstLine));
  const qint64 end = lastLine < file_->lineCount() ? file_->lineStart(lastLine) : file_->data().size();
  const auto to = static_cast<std::uint32_t>(std::min(end, from + kLongest));

  // Every byte gets the style of the last stroke over it.
  std::vector<TextStyle> styles = {{.ink = Ink::kCodeText}};
  std::vector<std::uint8_t> painted(to - from);
  for (const Part& part : parts_) {
    const SyntaxQuery& query = part.grammar->highlights();
    std::vector<Stroke> strokes;
    eachMatch(query, part.tree, file_->data(), from, to, [&](const TSQueryMatch& match) {
      for (const TSQueryCapture& capture : std::span(match.captures, match.capture_count)) {
        const auto& style = query.style(capture.index);
        if (!style) continue;
        const auto [later, earlier] = query.offset(match, capture.index);
        const std::uint32_t start = ts_node_start_byte(capture.node) + static_cast<std::uint32_t>(later);
        const std::uint32_t stop = ts_node_end_byte(capture.node) + static_cast<std::uint32_t>(earlier);
        if (stop <= from || start >= to || start >= stop) continue;
        strokes.push_back({.priority = query.priority(match),
                           .start = start,
                           .end = stop,
                           .pattern = match.pattern_index,
                           .style = *style});
      }
    });
    // As in Neovim: smaller pieces lie on top of larger ones, later patterns on top of earlier ones.
    std::ranges::stable_sort(strokes, {}, [](const Stroke& each) {
      return std::tuple(each.priority, each.start, ~each.end, each.pattern);
    });
    for (const Stroke& stroke : strokes) {
      auto style = std::ranges::find(styles, stroke.style);
      if (style == styles.end()) style = styles.insert(styles.end(), stroke.style);
      const auto index = static_cast<std::uint8_t>(style - styles.begin());
      const std::uint32_t start = std::max(stroke.start, from) - from;
      std::fill_n(painted.begin() + start, std::min(stroke.end, to) - from - start, index);
    }
  }

  for (std::size_t i = 0; i < lines.size(); ++i) {
    const qint64 line = firstLine + static_cast<qint64>(i);
    const qint64 start = file_->lineStart(line) - from;
    const qint64 stop = std::min<qint64>(start + file_->line(line).size(), to - from);
    for (qint64 at = start; at < stop;) {
      const std::uint8_t style = painted[static_cast<std::size_t>(at)];
      const qint64 begin = at;
      while (at < stop && painted[static_cast<std::size_t>(at)] == style)
        ++at;
      if (style != 0)
        lines[i].push_back({.start = static_cast<int>(begin - start),
                            .length = static_cast<int>(at - begin),
                            .style = styles[style]});
    }
  }
  return lines;
}

}  // namespace peek
