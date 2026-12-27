#include "text/TextContent.hpp"

#include <algorithm>
#include <cmath>

#include "text/LineText.hpp"

namespace peek {

void TextContent::setFile(std::shared_ptr<const TextFile> file) {
  const bool goesOn = file_ && file && file->data().startsWith(file_->data());
  file_ = std::move(file);
  if (!goesOn) {
    colors_.clear();
    Q_EMIT reset();
  }
  coloring_.clear();
  tree_.reset();
  Q_EMIT countChanged();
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
  if (!file_) return 0;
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
        Q_EMIT rowsChanged(block * kBlock, (block + 1) * kBlock);
      });
}

void TextContent::pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) {
  if (!file_ || row >= file_->lineCount()) return;
  static const std::vector<ByteSpan> kNone;
  const auto colors = colors_.find(row / kBlock);
  if (colors == colors_.end()) askFor(row / kBlock);
  const auto inBlock = static_cast<std::size_t>(row % kBlock);
  const bool isColored = colors != colors_.end() && inBlock < colors->second.size();
  LineText line = file_->isBinary() ? showBytes(file_->line(row))
                                    : showLine(file_->line(row), isColored ? colors->second[inBlock] : kNone);
  const TextStyle plain{.ink = Ink::kCodeText};
  if (line.text.size() <= kWide) {
    into.push_back(
        {.x = 0, .width = 0, .text = std::move(line.text), .style = plain, .spans = std::move(line.spans)});
    return;
  }
  // Only the part that is seen. Laying out 20 000 characters would take longer than a frame.
  const auto from =
      std::clamp<qsizetype>(static_cast<qsizetype>(metrics.left / metrics.character), 0, line.text.size());
  const auto to = std::clamp<qsizetype>(static_cast<qsizetype>(std::ceil(metrics.right / metrics.character)),
                                        from, line.text.size());
  RowPiece piece{.x = static_cast<double>(from) * metrics.character,
                 .width = 0,
                 .text = line.text.sliced(from, to - from),
                 .style = plain,
                 .spans = {}};
  for (const TextSpan& span : line.spans) {
    const auto start = std::max<qsizetype>(span.start, from);
    const auto stop = std::min<qsizetype>(span.start + span.length, to);
    if (start < stop)
      piece.spans.push_back({.start = static_cast<int>(start - from),
                             .length = static_cast<int>(stop - start),
                             .style = span.style});
  }
  into.push_back(std::move(piece));
}

}  // namespace peek
