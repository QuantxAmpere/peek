#pragma once

#include <QHash>
#include <QImage>
#include <QVariantMap>
#include <unordered_map>
#include <vector>

#include "blocks/RowProvider.hpp"
#include "core/JobPool.hpp"
#include "viewers/font/FontFacts.hpp"

namespace peek {

class FontDocument;

// All glyphs of a font, as many in a row as fit. The rows are pictures that are drawn in jobs when they come
// into view.
class GlyphRows : public RowProvider {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")
  Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged)

 public:
  static constexpr double kCell = 56;  // at the usual font size, which is 13

  explicit GlyphRows(FontDocument& font);

  void setBlocks(const std::vector<GlyphBlock>& blocks);

  int columns() const { return columns_; }

  void setColumns(int columns);

  qint64 count() const override { return static_cast<qint64>(rows_.size()); }

  void pieces(qint64 index, const RowMetrics& metrics, std::vector<RowPiece>& into) override;

  // The font looks different. The old pictures stay until the new ones are there.
  void redraw();

  qint64 memoryCost() const { return pictureBytes_; }

  // What is at a place: {glyph, code, name}. Empty if there is nothing.
  Q_INVOKABLE QVariantMap at(double index, int column) const;

 Q_SIGNALS:
  void columnsChanged();

 private:
  static constexpr std::size_t kMostPictures = 300;

  struct Row {
    std::size_t block = 0;
    std::size_t first = 0;
    bool isHeading = false;
  };

  struct Picture {
    QImage image;
    int cell = 0;
    bool isStale = true;
    Job drawing;
  };

  void lay();
  void draw(qint64 index, int cell);
  void forgetFar(qint64 row);

  FontDocument& font_;
  std::vector<GlyphBlock> blocks_;
  int columns_ = 0;
  std::vector<Row> rows_;
  std::unordered_map<qint64, Picture> pictures_;
  qint64 pictureBytes_ = 0;
};

}  // namespace peek
