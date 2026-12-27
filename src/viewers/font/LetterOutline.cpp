#include "viewers/font/LetterOutline.hpp"

#include <QSGFlatColorMaterial>
#include <QSGGeometryNode>
#include <algorithm>
#include <cmath>

namespace peek {
namespace {

constexpr double kThickness = 1.5;

double lengthOf(const QPolygonF& line) {
  double length = 0;
  for (qsizetype i = 1; i < line.size(); ++i)
    length += std::hypot(line[i].x() - line[i - 1].x(), line[i].y() - line[i - 1].y());
  return length;
}

// A thin rectangle from one point to another, as two triangles.
void addLine(std::vector<QPointF>& corners, QPointF from, QPointF to) {
  const QPointF way = to - from;
  const double length = std::hypot(way.x(), way.y());
  if (length <= 0) return;
  const QPointF side = QPointF(-way.y(), way.x()) * (kThickness / 2 / length);
  const std::initializer_list<QPointF> all = {from + side, from - side, to + side,
                                              to + side,   from - side, to - side};
  corners.insert(corners.end(), all);
}

}  // namespace

LetterOutline::LetterOutline(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents);
  connect(this, &LetterOutline::changed, this, [this] {
    lines_.clear();
    polish();
    update();
  });
}

void LetterOutline::setProgress(double progress) {
  if (progress_ == progress) return;
  progress_ = progress;
  if (progress_ < 1 && lines_.isEmpty()) polish();
  update();
  Q_EMIT progressChanged();
}

void LetterOutline::updatePolish() {
  // Only needed for the short time in which it draws itself.
  if (!font_ || progress_ >= 1) return;
  drawing_ = font_->draw<QList<QPolygonF>>(
      this, {.text = text_, .pixels = size_, .width = static_cast<int>(std::ceil(width())), .color = {}},
      [](FontFace& font, const FontWish& wish) { return font.outline(wish).toSubpathPolygons(); },
      [this](const QList<QPolygonF>& lines) {
        lines_ = lines;
        update();
      });
}

QSGNode* LetterOutline::updatePaintNode(QSGNode* node, UpdatePaintNodeData* /*data*/) {
  if (lines_.isEmpty() || progress_ >= 1) {
    delete node;
    return nullptr;
  }
  std::vector<QPointF> corners;
  for (const QPolygonF& line : lines_) {
    // All of them begin and end at the same time.
    double left = lengthOf(line) * progress_;
    for (qsizetype i = 1; i < line.size() && left > 0; ++i) {
      const QPointF way = line[i] - line[i - 1];
      const double length = std::hypot(way.x(), way.y());
      if (length > 0) addLine(corners, line[i - 1], line[i - 1] + (way * std::min(1.0, left / length)));
      left -= length;
    }
  }

  auto* shape = static_cast<QSGGeometryNode*>(node);
  if (shape == nullptr) {
    shape = new QSGGeometryNode;
    auto* geometry = new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(), 0);
    geometry->setDrawingMode(QSGGeometry::DrawTriangles);
    shape->setGeometry(geometry);
    shape->setMaterial(new QSGFlatColorMaterial);
    shape->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
  }
  shape->geometry()->allocate(static_cast<int>(corners.size()));
  QSGGeometry::Point2D* point = shape->geometry()->vertexDataAsPoint2D();
  for (const QPointF& corner : corners)
    (point++)->set(static_cast<float>(corner.x()), static_cast<float>(corner.y()));
  static_cast<QSGFlatColorMaterial*>(shape->material())->setColor(color_);
  shape->markDirty(QSGNode::DirtyGeometry | QSGNode::DirtyMaterial);
  return shape;
}

}  // namespace peek
