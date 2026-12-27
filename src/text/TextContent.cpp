#include "text/TextContent.hpp"

#include <algorithm>
#include <cmath>

#include "text/LineText.hpp"

namespace peek {
namespace {

constexpr TextStyle kPlain{.ink = Ink::kCodeText};

// The characters between two positions, with their colors.
RowPiece part(const LineText& line, qsizetype from, qsizetype to, double x) {
  RowPiece piece{.x = x, .width = 0, .text = line.text.sliced(from, to - from), .style = kPlain, .spans = {}};
  for (const TextSpan& span : line.spans) {
    const auto start = std::max<qsizetype>(span.start, from);
    const auto stop = std::min<qsizetype>(span.start + span.length, to);
    if (start < stop)
      piece.spans.push_back({.start = static_cast<int>(start - from),
                             .length = static_cast<int>(stop - start),
                             .style = span.style});
  }
  return piece;
}

}  // namespace

void TextContent::setFile(std::shared_ptr<const TextFile> file) {
  const bool goesOn = file_ && file && file->data().startsWith(file_->data());
  file_ = std::move(file);
  if (!goesOn) {
    colors_.clear();
    rows_ = {};
    Q_EMIT reset();
  }
  coloring_.clear();
  tree_.reset();
  Q_EMIT countChanged();
  wrap();
}

qint64 TextContent::count() const {
  if (!file_) return 0;
  return rows_.isEmpty() ? file_->lineCount() : rows_.count();
}

qint64 TextContent::numberOf(qint64 row) const {
  const qint64 line = rows_.lineOf(row);
  return rows_.rowOf(line) == row ? line + 1 : 0;
}

double TextContent::lineOf(double row) const {
  return static_cast<double>(rows_.lineOf(static_cast<qint64>(row)));
}

double TextContent::rowOf(double line) const {
  return static_cast<double>(rows_.rowOf(static_cast<qint64>(line)));
}

void TextContent::setColumns(int columns) {
  if (columns_ == columns) return;
  columns_ = columns;
  Q_EMIT columnsChanged();
  wrap();
}

void TextContent::wrap() {
  wrapping_.cancel();
  if (!file_) return;
  if (columns_ == 0) {
    if (!rows_.isEmpty()) setRows({});
    return;
  }
  if (file_->data().size() <= kAtOnce) {
    setRows(LineRows(*file_, columns_, {}));
    return;
  }
  wrapping_ = jobs_.run(
      JobPriority::kInteractive, this,
      [file = file_, columns = columns_](const std::stop_token& stop) {
        return LineRows(*file, columns, stop);
      },
      [this](LineRows rows) { setRows(std::move(rows)); });
}

void TextContent::setRows(LineRows rows) {
  Q_EMIT aboutToWrap();
  rows_ = std::move(rows);
  Q_EMIT countChanged();
  Q_EMIT reset();
  Q_EMIT wrapped();
}

void TextContent::setLanguage(const QByteArray& language, JobPriority priority) {
  if (language.isEmpty() || !file_ || file_->isBinary()) return;
  parsing_ = jobs_.run(
      priority, this,
      [file = file_, language](const std::stop_token& stop) {
        auto tree = SyntaxTree::parse(file, language, stop);
        // The first screen comes along, so that it does not need another round.
        LineSpans first = tree ? tree->spans(0, kBlock) : LineSpans();
        return std::pair(std::move(tree), std::move(first));
      },
      [this](std::pair<std::shared_ptr<const SyntaxTree>, LineSpans> parsed) {
        tree_ = std::move(parsed.first);
        if (!tree_) return;
        colors_.clear();
        colors_[0] = std::move(parsed.second);
        Q_EMIT rowsChanged(0, count());
      });
}

void TextContent::setPriority(JobPriority priority) {
  parsing_.setPriority(priority);
}

double TextContent::longestLine() const {
  if (!file_ || !rows_.isEmpty()) return 0;
  constexpr qint64 kPerByte = 4;  // <ff>
  const qint64 longest = file_->longestLine() * (file_->isBinary() ? kPerByte : 1);
  return static_cast<double>(std::min<qint64>(longest, LineText::kMost));
}

void TextContent::askFor(qint64 block) {
  if (!tree_ || coloring_.contains(block)) return;
  coloring_[block] = {};
  // Not now: this is in the middle of a frame.
  QMetaObject::invokeMethod(this, [this, block] { findColors(block); }, Qt::QueuedConnection);
}

void TextContent::findColors(qint64 block) {
  if (!tree_) return;
  coloring_[block] = jobs_.run(
      JobPriority::kInteractive, this,
      [tree = tree_, block](const std::stop_token&) { return tree->spans(block * kBlock, kBlock); },
      [this, block](LineSpans spans) {
        coloring_.erase(block);
        colors_[block] = std::move(spans);
        Q_EMIT rowsChanged(rows_.rowOf(block * kBlock), rows_.rowOf((block + 1) * kBlock));
      });
}

LineText TextContent::lineText(qint64 line) {
  static const std::vector<ByteSpan> kNone;
  const auto colors = colors_.find(line / kBlock);
  if (colors == colors_.end()) askFor(line / kBlock);
  const auto inBlock = static_cast<std::size_t>(line % kBlock);
  const bool isColored = colors != colors_.end() && inBlock < colors->second.size();
  return file_->isBinary() ? showBytes(file_->line(line))
                           : showLine(file_->line(line), isColored ? colors->second[inBlock] : kNone);
}

void TextContent::pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) {
  if (!file_ || row >= count()) return;
  if (!rows_.isEmpty()) {
    addPart(row, metrics, into);
    return;
  }
  LineText line = lineText(row);
  if (line.text.size() <= kWide) {
    into.push_back(
        {.x = 0, .width = 0, .text = std::move(line.text), .style = kPlain, .spans = std::move(line.spans)});
    return;
  }
  // Only the part that is seen. Laying out 20 000 characters would take longer than a frame.
  const auto from =
      std::clamp<qsizetype>(static_cast<qsizetype>(metrics.left / metrics.character), 0, line.text.size());
  const auto to = std::clamp<qsizetype>(static_cast<qsizetype>(std::ceil(metrics.right / metrics.character)),
                                        from, line.text.size());
  into.push_back(part(line, from, to, static_cast<double>(from) * metrics.character));
}

void TextContent::addPart(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) {
  const qint64 index = rows_.lineOf(row);
  const auto number = static_cast<std::size_t>(row - rows_.rowOf(index));
  const LineText line = lineText(index);
  const WrappedLine wrapped = wrapLine(line.text, rows_.columns());
  if (number >= wrapped.starts.size()) return;
  const qsizetype to = number + 1 < wrapped.starts.size() ? wrapped.starts[number + 1] : line.text.size();
  into.push_back(
      part(line, wrapped.starts[number], to, number == 0 ? 0 : wrapped.indent * metrics.character));
}

}  // namespace peek
