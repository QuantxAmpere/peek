#include "blocks/RowsItem.hpp"

#include <QFontMetricsF>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGNode>
#include <QSGRectangleNode>
#include <QSGTextNode>
#include <QSGTexture>
#include <algorithm>
#include <cmath>

#include "theme/Theme.hpp"

namespace peek {
namespace {

constexpr double kRowsAround = 1;        // screens in which rows are kept
constexpr int kAheadPerFrame = 6;        // rows that are built before they are seen
constexpr double kColumnsAround = 0.75;  // screens on each side, for wide rows
constexpr qint64 kBaseStep = 512;

}  // namespace

struct RowsItem::Layout {
  QPointF position;
  std::unique_ptr<QTextLayout> text;
};

// Lives on the render thread.
class RowsItem::Node : public QSGTransformNode {
 public:
  std::map<qint64, std::weak_ptr<QSGTexture>> pictures;  // by the key of the image; many rows have the same

  struct Drawn {
    std::vector<std::shared_ptr<QSGTexture>> pictures;  // the nodes need them
    std::unique_ptr<QSGTransformNode> node;
  };

  std::map<qint64, Drawn> rows;
  qint64 base = 0;  // the row that is at zero: floats are too coarse for places far down
};

RowsItem::RowsItem(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents);
  if (const Theme* theme = Theme::instance()) {
    connect(theme, &Theme::changed, this, &RowsItem::rebuildAll);
    connect(theme, &Theme::fontsChanged, this, &RowsItem::readFonts);
  }
  readFonts();
}

RowsItem::~RowsItem() = default;

void RowsItem::readFonts() {
  if (const Theme* theme = Theme::instance()) {
    mono_ = theme->fontMono();
    ui_ = theme->fontUi();
  }
  mono_.setPixelSize(std::max(1, static_cast<int>(std::lround(fontSize_))));
  ui_.setPixelSize(mono_.pixelSize());
  ui_.setFeature("tnum", 1);
  mono_.setBold(isBold_);
  ui_.setWeight(isBold_ ? QFont::DemiBold : QFont::Normal);
  const QFontMetricsF metrics(mono_);
  character_ = metrics.horizontalAdvance(QLatin1Char('0'));
  monoAscent_ = metrics.ascent();
  monoHeight_ = metrics.height();
  uiHeight_ = QFontMetricsF(ui_).height();
  rebuildAll();
  Q_EMIT lookChanged();
}

void RowsItem::setRows(RowProvider* rows) {
  if (rows_ == rows) return;
  if (rows_) disconnect(rows_, nullptr, this, nullptr);
  rows_ = rows;
  if (rows_) {
    connect(rows_, &RowProvider::reset, this, &RowsItem::rebuildAll);
    connect(rows_, &RowProvider::countChanged, this, [this] {
      polish();
      update();
    });
    connect(rows_, &RowProvider::rowsChanged, this, [this](qint64 from, qint64 to) {
      for (auto row = known_.lower_bound(from); row != known_.end() && row->first < to; ++row)
        row->second.isStale = true;
      polish();
      update();
    });
  }
  rebuildAll();
  Q_EMIT rowsChanged();
}

void RowsItem::setDown(double down) {
  if (down_ == down) return;
  down_ = down;
  polish();
  update();
  Q_EMIT placeChanged();
}

void RowsItem::setAcross(double across) {
  if (across_ == across) return;
  across_ = across;
  if (rows_ && rows_->isWide()) polish();
  update();
  Q_EMIT placeChanged();
}

void RowsItem::setRowHeight(double height) {
  if (rowHeight_ == height || height <= 0) return;
  rowHeight_ = height;
  rebuildAll();
  Q_EMIT lookChanged();
}

void RowsItem::setFontSize(double size) {
  if (fontSize_ == size) return;
  fontSize_ = size;
  readFonts();
}

void RowsItem::setStriped(bool striped) {
  isStriped_ = striped;
  rebuildAll();
  Q_EMIT lookChanged();
}

void RowsItem::setBold(bool bold) {
  if (isBold_ == bold) return;
  isBold_ = bold;
  readFonts();
}

void RowsItem::rebuildAll() {
  isAllNew_ = true;
  known_.clear();
  built_.clear();
  polish();
  update();
}

bool RowsItem::covers(const Row& row) const {
  return !rows_->isWide() || (row.left <= across_ && row.right >= across_ + width());
}

void RowsItem::updatePolish() {
  if (!rows_ || height() <= 0) {
    known_.clear();
    built_.clear();
    return;
  }
  const qint64 count = rows_->count();
  const auto at = [&](double y) {
    return std::clamp(static_cast<qint64>(std::floor(y / rowHeight_)), qint64{0}, count);
  };
  const qint64 first = at(down_);
  const qint64 last = std::min(count, at(down_ + height()) + 1);
  const double around = kRowsAround * height();
  const qint64 firstKept = at(down_ - around);
  const qint64 lastKept = std::min(count, at(down_ + height() + around) + 1);
  std::erase_if(known_, [&](const auto& row) { return row.first < firstKept || row.first >= lastKept; });
  std::erase_if(built_, [&](const auto& row) { return row.first < firstKept || row.first >= lastKept; });

  // What is seen has to be there now. What comes next is spread over the frames.
  for (qint64 row = first; row < last; ++row) {
    const auto known = known_.find(row);
    if (known == known_.end() || known->second.isStale || !covers(known->second)) build(row);
  }
  int left = kAheadPerFrame;
  const auto prepare = [&](qint64 row) {
    const auto known = known_.find(row);
    const bool isGood = known != known_.end() && !known->second.isStale && covers(known->second);
    if (isGood || left == 0) return;
    build(row);
    --left;
  };
  for (qint64 step = 0; step < lastKept - firstKept && left > 0; ++step) {
    if (last + step < lastKept) prepare(last + step);
    if (first - 1 - step >= firstKept) prepare(first - 1 - step);
  }
  if (left == 0) {
    QMetaObject::invokeMethod(
        this,
        [this] {
          polish();
          update();
        },
        Qt::QueuedConnection);
  }
}

QList<QRectF> RowsItem::boxes() {
  QList<QRectF> all;
  if (!rows_) return all;
  const qint64 first = std::max<qint64>(0, static_cast<qint64>(down_ / rowHeight_));
  const qint64 last = std::min(rows_->count(), static_cast<qint64>((down_ + height()) / rowHeight_) + 1);
  for (qint64 index = first; index < last; ++index) {
    pieces_.clear();
    rows_->pieces(index, metrics(0), pieces_);
    for (const RowPiece& piece : pieces_) {
      qsizetype indent = 0;
      while (indent < piece.text.size() && piece.text[indent] == u' ')
        ++indent;
      double length = static_cast<double>(piece.text.size() - indent) * character_;
      double x = piece.x + (static_cast<double>(indent) * character_);
      if (piece.width > 0) length = std::min(length, piece.width);
      if (piece.isRight) x = piece.x + piece.width - length;
      if (piece.isCentered) x = piece.x + (piece.width - length) / 2;
      if (length > 0)
        all.append({x - across_, (static_cast<double>(index) * rowHeight_) - down_ + (rowHeight_ * 0.25),
                    length, rowHeight_ * 0.5});
    }
  }
  return all;
}

QTextCharFormat RowsItem::formatOf(const TextStyle& style) const {
  static const Palette kNone;
  const Theme* theme = Theme::instance();
  QTextCharFormat format;
  format.setForeground(inkColor(style.ink, theme != nullptr ? theme->palette() : kNone));
  if (style.isBold) format.setFontWeight(QFont::Bold);
  if (style.isItalic) format.setFontItalic(true);
  if (style.isUnderlined) format.setFontUnderline(true);
  return format;
}

RowMetrics RowsItem::metrics(double around) const {
  return {.character = character_,
          .fontSize = fontSize_,
          .left = across_ - around,
          .right = across_ + width() + around,
          .pixels = window() != nullptr ? window()->effectiveDevicePixelRatio() : 1};
}

void RowsItem::build(qint64 index) {
  const RowMetrics range = metrics(width() * kColumnsAround);
  const Row row{.left = range.left, .right = range.right};
  pieces_.clear();
  rows_->pieces(index, range, pieces_);
  Built& built = built_[index];
  built = {};
  for (RowPiece& piece : pieces_) {
    double x = piece.x;
    double room = piece.width;
    if (piece.fill.isValid()) built.swatches.emplace_back(QRectF(x, 0, room, rowHeight_), piece.fill);
    if (piece.swatch.isValid()) {
      const double size = std::round(rowHeight_ * 0.45);
      built.swatches.emplace_back(QRectF(x, std::round((rowHeight_ - size) / 2), size, size), piece.swatch);
      x += size + 6;
      room = std::max(1.0, room - size - 6);
    }
    if (!piece.picture.isNull()) {
      const QSizeF size = QSizeF(piece.picture.size()) / range.pixels;
      built.pictures.emplace_back(QRectF({x, (rowHeight_ - size.height()) / 2}, size), piece.picture);
    }
    if (piece.text.isEmpty()) continue;
    const QFont& font = piece.font == RowFont::kMono ? mono_ : ui_;
    if (piece.width > 0) {
      // Measuring is only worth it if it might not fit.
      const QFontMetricsF metrics(font);
      double needed = metrics.horizontalAdvance(piece.text);
      if (needed > room) {
        piece.text = metrics.elidedText(piece.text, Qt::ElideRight, room);
        needed = metrics.horizontalAdvance(piece.text);
      }
      if (piece.isRight) x += std::max(0.0, room - needed);
      if (piece.isCentered) x += std::max(0.0, room - needed) / 2;
    }
    auto text = std::make_unique<QTextLayout>(piece.text, font);
    text->setCacheEnabled(true);
    // Qt wants every character in one range only.
    QList<QTextLayout::FormatRange> formats;
    const auto length = static_cast<int>(piece.text.size());
    int done = 0;
    const auto add = [&](int end, const TextStyle& style) {
      if (end > done) formats.append({.start = done, .length = end - done, .format = formatOf(style)});
      if (end > done && piece.color.isValid()) formats.last().format.setForeground(piece.color);
      done = std::max(done, end);
    };
    for (const TextSpan& span : piece.spans) {
      add(std::min(span.start, length), piece.style);
      add(std::min(span.start + span.length, length), span.style);
    }
    add(length, piece.style);
    text->setFormats(formats);
    text->beginLayout();
    QTextLine line = text->createLine();
    line.setPosition({0, 0});
    text->endLayout();
    const double height = piece.font == RowFont::kMono ? monoHeight_ : uiHeight_;
    // On whole pixels, and all fonts of a row at the same height, whatever a fallback font does to the line.
    const double y = std::round((rowHeight_ - height) / 2) +
                     (piece.font == RowFont::kMono ? monoAscent_ - line.ascent() : 0);
    built.layouts.push_back({.position = {std::round(x), y}, .text = std::move(text)});
  }
  known_[index] = row;
}

QSGNode* RowsItem::updatePaintNode(QSGNode* node, UpdatePaintNodeData* /*data*/) {
  auto* root = static_cast<Node*>(node);
  if (!rows_ || height() <= 0) {
    delete root;
    return nullptr;
  }
  if (root == nullptr) {
    root = new Node;
    isAllNew_ = false;
  }
  if (std::exchange(isAllNew_, false)) {
    root->rows.clear();
    root->pictures.clear();
  }
  std::erase_if(root->rows, [this](const auto& row) { return !known_.contains(row.first); });

  const auto place = [&](QSGTransformNode& row, qint64 index) {
    QMatrix4x4 matrix;
    matrix.translate(0, static_cast<float>(static_cast<double>(index - root->base) * rowHeight_));
    row.setMatrix(matrix);
  };
  const qint64 base = static_cast<qint64>(down_ / rowHeight_) / kBaseStep * kBaseStep;
  if (base != root->base) {
    root->base = base;
    for (const auto& [index, row] : root->rows)
      place(*row.node, index);
  }

  const double ratio = window()->effectiveDevicePixelRatio();
  const auto onPixels = [ratio](double value) { return std::round(value * ratio) / ratio; };
  const Theme* theme = Theme::instance();
  for (auto& [index, built] : built_) {
    auto row = std::make_unique<QSGTransformNode>();
    std::vector<std::shared_ptr<QSGTexture>> pictures;
    row->setFlag(QSGNode::OwnedByParent, false);
    const auto addRectangle = [&](const QRectF& area, const QColor& color) {
      QSGRectangleNode* rectangle = window()->createRectangleNode();
      rectangle->setRect(area);
      rectangle->setColor(color);
      row->appendChildNode(rectangle);
    };
    if (isStriped_ && index % 2 == 1 && theme != nullptr) {
      constexpr double kFar = 1e5;
      addRectangle({-kFar, 0, 2 * kFar, rowHeight_}, theme->surface());
    }
    for (const auto& [area, color] : built.swatches)
      addRectangle(area, color);
    for (const auto& [area, image] : built.pictures) {
      std::shared_ptr<QSGTexture> texture = root->pictures[image.cacheKey()].lock();
      if (!texture) {
        texture.reset(window()->createTextureFromImage(image));
        root->pictures[image.cacheKey()] = texture;
      }
      pictures.push_back(texture);
      QSGImageNode* picture = window()->createImageNode();
      picture->setTexture(texture.get());
      picture->setFiltering(QSGTexture::Linear);
      picture->setRect({{onPixels(area.x()), onPixels(area.y())}, area.size()});
      row->appendChildNode(picture);
    }
    if (!built.layouts.empty()) {
      QSGTextNode* text = window()->createTextNode();
      text->setRenderType(static_cast<QSGTextNode::RenderType>(QQuickWindow::textRenderType()));
      for (const Layout& layout : built.layouts)
        text->addTextLayout(layout.position, layout.text.get());
      row->appendChildNode(text);
    }
    place(*row, index);
    root->appendChildNode(row.get());
    root->rows[index] = {.pictures = std::move(pictures), .node = std::move(row)};
  }
  built_.clear();
  std::erase_if(root->pictures, [](const auto& picture) { return picture.second.expired(); });

  QMatrix4x4 matrix;
  matrix.translate(static_cast<float>(onPixels(-across_)),
                   static_cast<float>(onPixels((static_cast<double>(base) * rowHeight_) - down_)));
  root->setMatrix(matrix);
  return root;
}

void RowsItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
  QQuickItem::geometryChange(newGeometry, oldGeometry);
  polish();
  update();
}

void RowsItem::itemChange(ItemChange change, const ItemChangeData& data) {
  if (change == ItemSceneChange || change == ItemDevicePixelRatioHasChanged) rebuildAll();
  QQuickItem::itemChange(change, data);
}

}  // namespace peek
