#include "viewers/font/GlyphRows.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "core/Format.hpp"
#include "theme/Theme.hpp"
#include "viewers/font/FontDocument.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr double kUsualSize = 13;
constexpr double kGlyph = 0.5;  // the size of a glyph in its cell

}  // namespace

GlyphRows::GlyphRows(FontDocument& font) : font_(font) {
  if (const Theme* theme = Theme::instance()) connect(theme, &Theme::changed, this, &GlyphRows::redraw);
}

void GlyphRows::setBlocks(const std::vector<GlyphBlock>& blocks) {
  blocks_ = blocks;
  lay();
}

void GlyphRows::setColumns(int columns) {
  if (columns_ == columns || columns < 1) return;
  columns_ = columns;
  lay();
  Q_EMIT columnsChanged();
}

void GlyphRows::lay() {
  rows_.clear();
  pictures_.clear();
  pictureBytes_ = 0;
  if (columns_ > 0) {
    for (std::size_t block = 0; block < blocks_.size(); ++block) {
      rows_.push_back({.block = block, .isHeading = true});
      for (std::size_t first = 0; first < blocks_[block].glyphs.size();
           first += static_cast<std::size_t>(columns_))
        rows_.push_back({.block = block, .first = first});
    }
  }
  Q_EMIT reset();
  Q_EMIT countChanged();
}

void GlyphRows::redraw() {
  for (auto& [row, picture] : pictures_)
    picture.isStale = true;
  Q_EMIT rowsChanged(0, count());
}

void GlyphRows::pieces(qint64 index, const RowMetrics& metrics, std::vector<RowPiece>& into) {
  if (index < 0 || index >= count()) return;
  const Row& row = rows_[static_cast<std::size_t>(index)];
  if (row.isHeading) {
    const GlyphBlock& block = blocks_[row.block];
    const auto length = static_cast<int>(block.name.size());
    const QString amount = u"   "_s + formatCount(block.glyphs.size());
    into.push_back({.text = block.name + amount,
                    .style = {},
                    .spans = {{.start = length,
                               .length = static_cast<int>(amount.size()),
                               .style = {.ink = Ink::kTextDim}}},
                    .font = RowFont::kUi});
    return;
  }
  const int cell = static_cast<int>(std::lround(kCell * metrics.fontSize / kUsualSize * metrics.pixels));
  const auto known = pictures_.find(index);
  if (known == pictures_.end() || known->second.isStale || known->second.cell != cell) draw(index, cell);
  const Picture& picture = pictures_[index];
  if (!picture.image.isNull() && picture.cell == cell)
    into.push_back({.text = {}, .style = {}, .spans = {}, .picture = picture.image});
}

void GlyphRows::draw(qint64 index, int cell) {
  forgetFar(index);
  Picture& picture = pictures_[index];
  picture.isStale = false;
  picture.cell = cell;
  const Row& row = rows_[static_cast<std::size_t>(index)];
  const std::vector<FontGlyph>& all = blocks_[row.block].glyphs;
  std::vector<std::uint32_t> glyphs;
  for (std::size_t i = row.first; i < std::min(all.size(), row.first + static_cast<std::size_t>(columns_));
       ++i)
    glyphs.push_back(all[i].glyph);
  const Theme* theme = Theme::instance();
  picture.drawing = font_.draw<QImage>(
      this, {.text = {}, .pixels = cell * kGlyph, .color = theme != nullptr ? theme->text() : QColor()},
      [glyphs = std::move(glyphs), cell](FontFace& font, const FontWish& wish) {
        return font.drawCells(glyphs, cell, wish);
      },
      [this, index](const QImage& image) {
        QImage& old = pictures_[index].image;
        pictureBytes_ += image.sizeInBytes() - old.sizeInBytes();
        old = image;
        Q_EMIT rowsChanged(index, index + 1);
      });
}

void GlyphRows::forgetFar(qint64 row) {
  if (pictures_.size() < kMostPictures) return;
  std::erase_if(pictures_, [&](const auto& each) {
    const bool isFar = std::abs(each.first - row) > static_cast<qint64>(kMostPictures) / 3;
    if (isFar) pictureBytes_ -= each.second.image.sizeInBytes();
    return isFar;
  });
}

QVariantMap GlyphRows::at(double index, int column) const {
  if (index < 0 || index >= static_cast<double>(count()) || column < 0 || column >= columns_) return {};
  const Row& row = rows_[static_cast<std::size_t>(index)];
  const std::vector<FontGlyph>& all = blocks_[row.block].glyphs;
  const std::size_t place = row.first + static_cast<std::size_t>(column);
  if (row.isHeading || place >= all.size()) return {};
  const FontGlyph& glyph = all[place];
  const bool hasCode = glyph.code != FontGlyph::kNone;
  return {{u"glyph"_s, glyph.glyph},
          {u"code"_s, hasCode ? u"U+%1"_s.arg(static_cast<std::uint32_t>(glyph.code), 4, 16, u'0').toUpper()
                              : u"Glyph %1"_s.arg(glyph.glyph)},
          {u"name"_s, hasCode ? characterName(glyph.code) : font_.glyphName(glyph.glyph)}};
}

}  // namespace peek
