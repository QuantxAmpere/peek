#include "ui/EntryRows.hpp"

#include <QHash>
#include <QMimeDatabase>
#include <algorithm>
#include <cmath>

#include "theme/Theme.hpp"
#include "ui/FileIcons.hpp"
#include "ui/LucideIconProvider.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

// At the usual font size.
constexpr double kUsualSize = 13;
constexpr double kIndent = 18;
constexpr double kIcon = 16;
constexpr double kLock = 12;
constexpr double kGap = 8;
constexpr double kLeastName = 120;

// What kind of file it is by its name alone. Asked for every row that comes into view, so the answers are
// kept.
QString mimeOf(const QString& name, bool isFolder) {
  if (isFolder) return u"inode/directory"_s;
  static QHash<QString, QString> known;
  const qsizetype dot = name.lastIndexOf(u'.');
  // Without an extension the whole name counts, "Makefile" for example.
  const QString key = dot < 0 ? name : name.sliced(dot).toLower();
  const auto found = known.constFind(key);
  if (found != known.cend()) return *found;
  constexpr qsizetype kMost = 4096;
  if (known.size() > kMost) known.clear();
  return *known.insert(key, QMimeDatabase().mimeTypeForFile(name, QMimeDatabase::MatchExtension).name());
}

// The same picture for all rows, so that there is only one texture.
QImage lock(int pixels) {
  static QImage picture;
  static QColor drawn;
  const Theme* theme = Theme::instance();
  const QColor color = theme != nullptr ? theme->textDim() : QColor();
  if (picture.width() != pixels || drawn != color) {
    picture = LucideIconProvider().requestImage(u"lock/"_s + color.name(QColor::HexArgb).sliced(1), nullptr,
                                                QSize(pixels, pixels));
    drawn = color;
  }
  return picture;
}

}  // namespace

EntryRows::EntryRows(QObject* parent) : RowProvider(parent), header_(*this) {
  if (const FileIcons* icons = FileIcons::instance())
    connect(icons, &FileIcons::ready, this, [this] { Q_EMIT rowsChanged(0, count()); });
}

void EntryRows::setWidth(double width) {
  if (width_ == width) return;
  width_ = width;
  Q_EMIT reset();
  Q_EMIT header_.reset();
  Q_EMIT widthChanged();
}

void EntryRows::pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) {
  if (row < 0 || row >= count()) return;
  Entry shown = entry(row);
  const double scale = metrics.fontSize / kUsualSize;

  double end = width_;
  const std::vector<Column> all = columns();
  for (std::size_t i = all.size(); i-- > 0;) {
    const double width = all[i].width * scale;
    end -= width;
    if (static_cast<qsizetype>(i) >= shown.cells.size()) continue;
    into.push_back({.x = end,
                    .width = width,
                    .text = std::move(shown.cells[static_cast<qsizetype>(i)]),
                    .style = {.ink = Ink::kTextDim},
                    .spans = {},
                    .font = RowFont::kUi,
                    .isRight = true});
  }

  double x = 0;
  if (shown.depth >= 0) {
    x = shown.depth * kIndent * scale;
    if (shown.hasContent)
      into.push_back({.x = x,
                      .text = shown.isOpen ? u"▾"_s : u"▸"_s,
                      .style = {.ink = Ink::kTextDim},
                      .spans = {},
                      .font = RowFont::kUi});
    if (shown.isLocked) {
      const int pixels = static_cast<int>(std::lround(kLock * scale * metrics.pixels));
      into.push_back({.x = x, .text = {}, .style = {}, .spans = {}, .picture = lock(pixels)});
    }
    x += kIndent * scale;
  }
  if (FileIcons* icons = FileIcons::instance()) {
    const int pixels = static_cast<int>(std::lround(kIcon * scale * metrics.pixels));
    into.push_back({.x = x,
                    .text = {},
                    .style = {},
                    .spans = {},
                    .picture = icons->find(mimeOf(shown.name, shown.isFolder), pixels)});
  }
  x += (kIcon + kGap) * scale;

  const auto length = static_cast<int>(shown.name.size());
  RowPiece name{.x = x,
                .width = std::max(kLeastName * scale, end - x - (kGap * scale)),
                .text = std::move(shown.name),
                .style = {.ink = shown.isDim ? Ink::kTextDim : Ink::kText},
                .spans = {},
                .font = RowFont::kUi};
  if (!shown.note.isEmpty()) {
    name.text += u"   "_s + shown.note;
    name.spans.push_back({.start = length,
                          .length = static_cast<int>(name.text.size()) - length,
                          .style = {.ink = Ink::kTextDim}});
  }
  into.push_back(std::move(name));
}

}  // namespace peek
