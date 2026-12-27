#include "scene/MeshItem.hpp"

#include <QQuickWindow>

#include "scene/MeshRenderer.hpp"

namespace peek {

void MeshItem::setSource(MeshSource* source) {
  if (source_ == source) return;
  if (source_) disconnect(source_, nullptr, this, nullptr);
  source_ = source;
  if (source_) connect(source_, &MeshSource::changed, this, &MeshItem::meshChanged);
  Q_EMIT sourceChanged();
  wasEmpty_ = true;
  meshChanged();
}

void MeshItem::meshChanged() {
  // Before a mesh is there, the ground is seen as if something of a common size stood on it.
  static constexpr Bounds kNothingYet = {.low = {-50, -50, 0}, .high = {50, 50, 50}};
  const Bounds bounds = source_ ? source_->bounds() : Bounds();
  if (camera() != nullptr) {
    if (wasEmpty_)
      camera()->setBounds(bounds.isEmpty() ? kNothingYet : bounds);
    else
      camera()->adjustBounds(bounds);
  }
  wasEmpty_ = bounds.isEmpty();
  update();
}

void MeshItem::setReveal(double reveal) {
  reveal_ = reveal;
  Q_EMIT lookChanged();
  update();
}

void MeshItem::setWireframe(double amount) {
  wireframe_ = amount;
  Q_EMIT lookChanged();
  update();
}

void MeshItem::setBuilt(double triangles) {
  built_ = triangles;
  Q_EMIT lookChanged();
  update();
}

void MeshItem::set(float& value, double to) {
  value = static_cast<float>(to);
  Q_EMIT lookChanged();
  update();
}

Sketch::Look MeshItem::sketch() const {
  Sketch::Look look = sketch_;
  look.scale = window() == nullptr ? 1 : static_cast<float>(window()->effectiveDevicePixelRatio());
  return look;
}

QQuickRhiItemRenderer* MeshItem::createRenderer() {
  return new MeshRenderer;
}

}  // namespace peek
