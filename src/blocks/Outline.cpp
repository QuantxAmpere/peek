#include "blocks/Outline.hpp"

#include <QSGGeometryNode>
#include <algorithm>
#include <array>
#include <utility>

#include "blocks/OutlineMaterial.hpp"

namespace peek {
namespace {

struct Vertex {
  float x, y;           // on the item
  float inX, inY;       // in the box
  float width, height;  // of the box
  float order;          // from 0 for the first one to 1 for the last
};

const QSGGeometry::AttributeSet& attributes() {
  static const std::array<QSGGeometry::Attribute, 4> kList = {QSGGeometry::Attribute::create(0, 2, QSGGeometry::FloatType, true), QSGGeometry::Attribute::create(1, 2, QSGGeometry::FloatType),
                                                              QSGGeometry::Attribute::create(2, 2, QSGGeometry::FloatType), QSGGeometry::Attribute::create(3, 1, QSGGeometry::FloatType)};
  static const QSGGeometry::AttributeSet kSet = {.count = kList.size(), .stride = sizeof(Vertex), .attributes = kList.data()};
  return kSet;
}

class Node : public QSGGeometryNode {
 public:
  Node() {
    geometry_.setDrawingMode(QSGGeometry::DrawTriangles);
    setGeometry(&geometry_);
    setMaterial(&material);
  }

  void setBoxes(const QList<QRectF>& boxes) {
    constexpr int kCorners = 6;
    geometry_.allocate(static_cast<int>(boxes.size()) * kCorners);
    auto* vertex = static_cast<Vertex*>(geometry_.vertexData());
    for (qsizetype i = 0; i < boxes.size(); ++i) {
      const QRectF& box = boxes[i];
      const auto order = static_cast<float>(i) / static_cast<float>(std::max<qsizetype>(1, boxes.size() - 1));
      for (const auto& [right, down] : std::array<std::pair<int, int>, kCorners>{{{0, 0}, {1, 0}, {0, 1}, {0, 1}, {1, 0}, {1, 1}}}) {
        const double x = right * box.width();
        const double y = down * box.height();
        *vertex++ = {.x = static_cast<float>(box.x() + x),
                     .y = static_cast<float>(box.y() + y),
                     .inX = static_cast<float>(x),
                     .inY = static_cast<float>(y),
                     .width = static_cast<float>(box.width()),
                     .height = static_cast<float>(box.height()),
                     .order = order};
      }
    }
    markDirty(DirtyGeometry);
  }

  OutlineMaterial material;

 private:
  QSGGeometry geometry_{attributes(), 0};
};

}  // namespace

Outline::Outline(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents);
}

void Outline::setBoxes(const QList<QRectF>& boxes) {
  if (boxes_ == boxes) return;
  boxes_ = boxes;
  areBoxesNew_ = true;
  update();
  Q_EMIT boxesChanged();
}

void Outline::setFill(const QColor& color) {
  fill_ = color;
  update();
  Q_EMIT lookChanged();
}

void Outline::setEdge(const QColor& color) {
  edge_ = color;
  update();
  Q_EMIT lookChanged();
}

void Outline::setSheen(double sheen) {
  if (sheen_ == sheen) return;
  sheen_ = sheen;
  update();
  Q_EMIT lookChanged();
}

void Outline::setProgress(double progress) {
  if (progress_ == progress) return;
  progress_ = progress;
  update();
  Q_EMIT lookChanged();
}

QSGNode* Outline::updatePaintNode(QSGNode* node, UpdatePaintNodeData* /*data*/) {
  if (boxes_.isEmpty() || progress_ >= 1) {
    delete node;
    areBoxesNew_ = true;
    return nullptr;
  }
  auto* outline = static_cast<Node*>(node);
  if (outline == nullptr) outline = new Node;
  if (areBoxesNew_) outline->setBoxes(boxes_);
  areBoxesNew_ = false;
  outline->material.fill = fill_;
  outline->material.edge = edge_;
  outline->material.sheen = static_cast<float>(sheen_);
  outline->material.progress = static_cast<float>(progress_);
  outline->material.width = static_cast<float>(width());
  outline->markDirty(QSGNode::DirtyMaterial);
  return outline;
}

}  // namespace peek
