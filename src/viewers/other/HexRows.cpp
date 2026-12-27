#include "viewers/other/HexRows.hpp"

#include <QFile>
#include <algorithm>

namespace peek {
namespace {

constexpr qint64 kRowsPerPage = HexRows::kPageSize / HexRows::kPerRow;
constexpr qint64 kRowsAhead = kRowsPerPage / 4;  // so close to the edge of a page, the next one is read
constexpr std::size_t kMostPages = 32;

constexpr int kGap = 3;  // characters between the address, the hex and the text
constexpr int kHexColumns =
    (static_cast<int>(HexRows::kPerRow) * 3) + 1;  // "00 " for each, and a gap in the middle

QByteArray readPage(const QByteArray& path, qint64 page) {
  QFile file(QFile::decodeName(path));
  if (!file.open(QIODevice::ReadOnly) || !file.seek(page * HexRows::kPageSize)) return {};
  return file.read(HexRows::kPageSize);
}

Ink inkOf(unsigned char byte) {
  if (byte == 0) return Ink::kTextDim;
  return byte >= 0x20 && byte < 0x7f ? Ink::kText : Ink::kAccent;
}

// Colors characters. Neighbors of the same color become one span, with the `gap` between them.
void color(std::vector<TextSpan>& spans, int start, int length, int gap, Ink ink) {
  if (ink == Ink::kText) return;
  const bool goesOn = !spans.empty() && spans.back().style.ink == ink &&
                      spans.back().start + spans.back().length + gap >= start;
  if (goesOn)
    spans.back().length = start + length - spans.back().start;
  else
    spans.push_back({.start = start, .length = length, .style = {.ink = ink}});
}

}  // namespace

HexRows::HexRows(JobPool& jobs, const FileInfo& info, QObject* parent)
    : RowProvider(parent), jobs_(jobs), path_(info.path), head_(info.head) {
  if (info.isRegular() && !info.head.isEmpty()) size_ = static_cast<qint64>(info.stat.stx_size);
  size_ = std::max<qint64>(size_, head_.size());  // files in /proc say that they are empty
  digits_ = std::max(4, static_cast<int>(QString::number(size_, 16).size()));
}

int HexRows::columns() const {
  return digits_ + kGap + kHexColumns + kGap - 1 + static_cast<int>(kPerRow);
}

void HexRows::pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) {
  const qint64 page = row / kRowsPerPage;
  if (row % kRowsPerPage < kRowsAhead) askFor(page - 1);
  if (row % kRowsPerPage >= kRowsPerPage - kRowsAhead) askFor(page + 1);
  into.push_back({.text = QString::number(row * kPerRow, 16).rightJustified(digits_, u'0'),
                  .style = {.ink = Ink::kTextDim},
                  .spans = {}});
  const QByteArrayView shown = bytes(row);
  if (shown.isEmpty()) {
    askFor(page);
    return;
  }
  constexpr int kTextColumn = kHexColumns + kGap - 1;
  RowPiece piece{.x = (digits_ + kGap) * metrics.character,
                 .text = QString(kTextColumn + shown.size(), u' '),
                 .style = {},
                 .spans = {}};
  std::vector<TextSpan> ofText;
  for (int i = 0; i < shown.size(); ++i) {
    const auto byte = static_cast<unsigned char>(shown[i]);
    const Ink ink = inkOf(byte);
    const int column = (i * 3) + (i >= kPerRow / 2 ? 1 : 0);
    constexpr QStringView kDigits = u"0123456789abcdef";
    piece.text[column] = kDigits[byte >> 4U];
    piece.text[column + 1] = kDigits[byte & 0xFU];
    piece.text[kTextColumn + i] =
        byte >= 0x20 && byte < 0x7f ? QChar(QLatin1Char(static_cast<char>(byte))) : QChar(u'·');
    color(piece.spans, column, 2, 1, ink);
    color(ofText, kTextColumn + i, 1, 0, ink);
  }
  piece.spans.insert(piece.spans.end(), ofText.begin(), ofText.end());
  into.push_back(std::move(piece));
}

QByteArrayView HexRows::bytes(qint64 row) const {
  const qint64 start = row * kPerRow;
  const qint64 count = std::min(kPerRow, size_ - start);
  if (start + count <= head_.size()) return QByteArrayView(head_).sliced(start, count);
  const auto page = pages_.find(row / kRowsPerPage);
  if (page == pages_.end()) return {};
  const qint64 inPage = start % kPageSize;
  // The file may have become shorter.
  if (inPage >= page->second.size()) return {};
  return QByteArrayView(page->second).sliced(inPage, std::min(count, page->second.size() - inPage));
}

void HexRows::askFor(qint64 page) {
  const bool isInHead = (page + 1) * kPageSize <= head_.size() || size_ <= head_.size();
  if (page < 0 || page * kPageSize >= size_ || isInHead || pages_.contains(page) || reading_.contains(page))
    return;
  reading_[page] = {};
  // Not now: this is in the middle of a frame.
  QMetaObject::invokeMethod(this, [this, page] { read(page); }, Qt::QueuedConnection);
}

void HexRows::read(qint64 page) {
  reading_[page] = jobs_.run(
      JobPriority::kInteractive, this,
      [path = path_, page](const std::stop_token&) { return readPage(path, page); },
      [this, page](QByteArray bytes) { take(page, std::move(bytes)); });
}

void HexRows::take(qint64 page, QByteArray bytes) {
  reading_.erase(page);
  pages_[page] = std::move(bytes);
  // The ones that are farthest away go first.
  while (pages_.size() > kMostPages) {
    const bool isFirstFarther = page - pages_.begin()->first > pages_.rbegin()->first - page;
    pages_.erase(isFirstFarther ? pages_.begin() : std::prev(pages_.end()));
  }
  Q_EMIT rowsChanged(page * kRowsPerPage, (page + 1) * kRowsPerPage);
}

}  // namespace peek
