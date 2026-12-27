#include "blocks/FlowItem.hpp"

#include <QImage>
#include <QPainter>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGNinePatchNode>
#include <QSGNode>
#include <QSGRectangleNode>
#include <QSGTextNode>
#include <QSGTexture>
#include <cmath>
#include <map>
#include <ranges>
#include <tuple>
#include <utility>

namespace peek {
namespace {

constexpr int kAheadPerFrame = 8;  // nodes that are made before they are seen
constexpr double kBaseStep = 8192;

}  // namespace

// Lives on the render thread.
class FlowItem::Node : public QSGTransformNode {
 public:
  int version = 0;  // of the layout. Not the layout itself: a closed window would keep all of it.
  std::map<std::size_t, std::unique_ptr<QSGTransformNode>> nodes;  // by fragment
  std::map<std::tuple<QRgb, QRgb, double>, QImage> corners;
  std::map<QString, std::unique_ptr<QSGTexture>> pictures;
  double base = 0;  // the height that is at zero: floats are too coarse for places far down
};

FlowItem::FlowItem(QQuickItem* parent) : QQuickItem(parent) {
  setFlag(ItemHasContents);
}

void FlowItem::setSource(FlowSource* source) {
  if (source_ == source) return;
  if (source_) disconnect(source_, nullptr, this, nullptr);
  source_ = source;
  layout_.reset();
  if (source_) {
    connect(source_, &FlowSource::layoutChanged, this, &FlowItem::takeLayout);
    connect(source_, &FlowSource::pictureLoaded, this, [this](const QString& path) {
      freshPictures_.insert(path);
      update();
    });
  }
  Q_EMIT sourceChanged();
  takeLayout();
}

void FlowItem::takeLayout() {
  const auto old = std::exchange(layout_, source_ ? source_->layout() : nullptr);
  ++version_;
  update();
  Q_EMIT layoutChanged();
  if (old && layout_) {
    const double place = layout_->placeOf(down_, *old);
    if (std::abs(place - down_) > 0.5) Q_EMIT moved(place);
  }
}

void FlowItem::setDown(double down) {
  if (down_ == down) return;
  down_ = down;
  update();
  Q_EMIT downChanged();
}

QString FlowItem::linkAt(double x, double y) const {
  if (!layout_) return {};
  const QPointF place(x, y + down_);
  // Backwards, because what comes later is on top.
  for (const FlowLink& link : std::views::reverse(layout_->links)) {
    if (link.area.contains(place)) return link.target;
  }
  return {};
}

double FlowItem::anchor(const QString& name) const {
  return layout_ ? layout_->anchors.value(name, -1) : -1;
}

QList<QRectF> FlowItem::boxes() const {
  QList<QRectF> all;
  if (!layout_) return all;
  const auto [first, last] = layout_->between(down_, down_ + height());
  for (std::size_t i = first; i < last; ++i) {
    const FlowFragment& fragment = layout_->fragments[i];
    const auto* text = std::get_if<FlowText>(&fragment.what);
    if (text == nullptr) continue;
    for (int j = 0; j < text->layout->lineCount(); ++j) {
      const QRectF line = text->layout->lineAt(j).naturalTextRect().translated(fragment.area.topLeft());
      all.append(line.translated(0, -down_).adjusted(0, line.height() * 0.2, 0, -line.height() * 0.2));
    }
  }
  return all;
}

QSGNode* FlowItem::makeNode(Node& root, const FlowFragment& fragment) {
  const double ratio = window()->effectiveDevicePixelRatio();
  const QRectF area(QPointF(0, 0), fragment.area.size());
  if (const auto* text = std::get_if<FlowText>(&fragment.what)) {
    QSGTextNode* node = window()->createTextNode();
    node->setRenderType(static_cast<QSGTextNode::RenderType>(QQuickWindow::textRenderType()));
    // Qt only reads it, but does not say so.
    auto* layout =
        const_cast<QTextLayout*>(text->layout.get());  // NOLINT(cppcoreguidelines-pro-type-const-cast)
    node->addTextLayout({0, 0}, layout);
    return node;
  }
  if (const auto* box = std::get_if<FlowBox>(&fragment.what)) {
    if (box->radius <= 0 && !box->edge.isValid()) {
      QSGRectangleNode* node = window()->createRectangleNode();
      node->setRect(area);
      node->setColor(box->fill);
      return node;
    }
    QImage& image = root.corners[{box->fill.rgba(), box->edge.rgba(), box->radius}];
    const double corner = std::ceil(box->radius + 1);
    if (image.isNull()) {
      image = QImage(QSizeF((2 * corner) + 1, (2 * corner) + 1).toSize() * std::ceil(ratio),
                     QImage::Format_ARGB32_Premultiplied);
      image.setDevicePixelRatio(std::ceil(ratio));
      image.fill(Qt::transparent);
      QPainter painter(&image);
      painter.setRenderHint(QPainter::Antialiasing);
      painter.setBrush(box->fill.isValid() ? QBrush(box->fill) : QBrush(Qt::NoBrush));
      painter.setPen(box->edge.isValid() ? QPen(box->edge, 1) : QPen(Qt::NoPen));
      const double inset = box->edge.isValid() ? 0.5 : 0;
      painter.drawRoundedRect(
          QRectF(QPointF(0, 0), image.deviceIndependentSize()).adjusted(inset, inset, -inset, -inset),
          box->radius, box->radius);
    }
    QSGNinePatchNode* node = window()->createNinePatchNode();
    node->setTexture(window()->createTextureFromImage(image));  // which belongs to the node
    node->setBounds(area);
    node->setPadding(corner, corner, corner, corner);
    node->setDevicePixelRatio(std::ceil(ratio));
    node->update();
    return node;
  }
  const QString& path = std::get<FlowPicture>(fragment.what).path;
  auto& texture = root.pictures[path];
  if (!texture) {
    const QImage image = source_->picture(path);
    if (image.isNull()) return nullptr;
    texture.reset(window()->createTextureFromImage(image));
    texture->setMipmapFiltering(QSGTexture::Linear);
    texture->setFiltering(QSGTexture::Linear);
  }
  QSGImageNode* node = window()->createImageNode();
  node->setTexture(texture.get());
  node->setRect(area);
  node->setFiltering(QSGTexture::Linear);
  node->setMipmapFiltering(QSGTexture::Linear);
  return node;
}

QSGNode* FlowItem::updatePaintNode(QSGNode* node, UpdatePaintNodeData* /*data*/) {
  auto* root = static_cast<Node*>(node);
  if (!layout_ || !source_ || height() <= 0) {
    delete root;
    return nullptr;
  }
  if (root == nullptr) root = new Node;
  if (root->version != version_) {
    root->nodes.clear();
    root->version = version_;
  }
  if (!freshPictures_.isEmpty()) {
    std::erase_if(root->nodes, [&](const auto& each) {
      const auto* picture = std::get_if<FlowPicture>(&layout_->fragments[each.first].what);
      return picture != nullptr && freshPictures_.contains(picture->path);
    });
    freshPictures_.clear();
  }

  const auto place = [&](std::size_t index, QSGTransformNode& each) {
    const QPointF corner = layout_->fragments[index].area.topLeft();
    QMatrix4x4 matrix;
    matrix.translate(static_cast<float>(corner.x()), static_cast<float>(corner.y() - root->base));
    each.setMatrix(matrix);
  };
  const double base = std::floor(down_ / kBaseStep) * kBaseStep;
  if (base != root->base) {
    root->base = base;
    for (const auto& [index, each] : root->nodes)
      place(index, *each);
  }

  const auto [firstKept, lastKept] = layout_->between(down_ - height(), down_ + (2 * height()));
  std::erase_if(root->nodes,
                [&](const auto& each) { return each.first < firstKept || each.first >= lastKept; });
  const auto make = [&](std::size_t index) {
    auto holder = std::make_unique<QSGTransformNode>();
    holder->setFlag(QSGNode::OwnedByParent, false);
    if (QSGNode* content = makeNode(*root, layout_->fragments[index])) holder->appendChildNode(content);
    place(index, *holder);
    // Keeps the order of the layout, whatever came into view first.
    const auto next = root->nodes.upper_bound(index);
    if (next == root->nodes.end())
      root->appendChildNode(holder.get());
    else
      root->insertChildNodeBefore(holder.get(), next->second.get());
    root->nodes[index] = std::move(holder);
  };
  // What is seen has to be there now. What comes next is spread over the frames.
  const auto [first, last] = layout_->between(down_, down_ + height());
  for (std::size_t i = first; i < last; ++i) {
    if (!root->nodes.contains(i)) make(i);
  }
  int left = kAheadPerFrame;
  const auto prepare = [&](std::size_t index) {
    if (left == 0 || root->nodes.contains(index)) return;
    make(index);
    --left;
  };
  for (std::size_t i = last; i < lastKept; ++i)
    prepare(i);
  for (std::size_t i = first; i-- > firstKept;)
    prepare(i);
  if (left == 0) QMetaObject::invokeMethod(this, &QQuickItem::update, Qt::QueuedConnection);

  const double ratio = window()->effectiveDevicePixelRatio();
  QMatrix4x4 matrix;
  matrix.translate(0, static_cast<float>(std::round((base - down_) * ratio) / ratio));
  root->setMatrix(matrix);
  return root;
}

void FlowItem::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
  QQuickItem::geometryChange(newGeometry, oldGeometry);
  update();
}

}  // namespace peek
