#include "scene/MeshItem.hpp"

#include "scene/MeshRenderer.hpp"

namespace peek {

void MeshItem::setSource(MeshSource* source) {
  if (source_ == source) return;
  if (source_) disconnect(source_, nullptr, this, nullptr);
  source_ = source;
  if (source_) connect(source_, &MeshSource::changed, this, &MeshItem::meshChanged);
  Q_EMIT sourceChanged();
  meshChanged();
}

void MeshItem::meshChanged() {
  // Before a mesh is there, the ground is seen as if something of a common size stood on it.
  static constexpr Bounds kNothingYet = {.low = {-50, -50, 0}, .high = {50, 50, 50}};
  if (camera() != nullptr) camera()->setBounds(mesh() ? mesh()->bounds : kNothingYet);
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

QQuickRhiItemRenderer* MeshItem::createRenderer() {
  return new MeshRenderer;
}

}  // namespace peek
