#pragma once

#include <memory>

#include "scene/MeshSource.hpp"
#include "scene/SceneItem.hpp"

namespace peek {

// Shows a mesh on its ground, as its camera sees it.
class MeshItem : public SceneItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(peek::MeshSource* source READ source WRITE setSource NOTIFY sourceChanged)
  Q_PROPERTY(double reveal READ reveal WRITE setReveal NOTIFY
                 lookChanged)  // 0 to 1: how high the solid part reaches
  Q_PROPERTY(double wireframe READ wireframe WRITE setWireframe NOTIFY lookChanged)

 public:
  using SceneItem::SceneItem;

  MeshSource* source() const { return source_; }

  void setSource(MeshSource* source);

  double reveal() const { return reveal_; }

  void setReveal(double reveal);

  double wireframe() const { return wireframe_; }

  void setWireframe(double amount);

  std::shared_ptr<const Mesh> mesh() const { return source_ ? source_->mesh() : nullptr; }

 Q_SIGNALS:
  void sourceChanged();
  void lookChanged();

 protected:
  QQuickRhiItemRenderer* createRenderer() override;

 private:
  void meshChanged();

  QPointer<MeshSource> source_;
  double reveal_ = 1;
  double wireframe_ = 0;
};

}  // namespace peek
