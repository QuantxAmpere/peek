#pragma once

#include <memory>

#include "scene/MeshSource.hpp"
#include "scene/SceneItem.hpp"
#include "scene/Sketch.hpp"

namespace peek {

// Shows a mesh on its ground, as its camera sees it.
class MeshItem : public SceneItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(peek::MeshSource* source READ source WRITE setSource NOTIFY sourceChanged)
  Q_PROPERTY(double reveal READ reveal WRITE setReveal NOTIFY
                 lookChanged)  // 0 to 1: how high the solid part reaches
  Q_PROPERTY(double wireframe READ wireframe WRITE setWireframe NOTIFY lookChanged)
  // How many triangles are seen. The others are there, but it is not their turn yet.
  Q_PROPERTY(double built READ built WRITE setBuilt NOTIFY lookChanged)
  Q_PROPERTY(double edges READ edges WRITE setEdges NOTIFY lookChanged)  // opacity
  Q_PROPERTY(double cloud READ cloud WRITE setCloud NOTIFY lookChanged)  // opacity
  Q_PROPERTY(double settled READ settled WRITE setSettled NOTIFY lookChanged)
  Q_PROPERTY(double scan READ scan WRITE setScan NOTIFY lookChanged)  // see Sketch::Look

 public:
  using SceneItem::SceneItem;

  MeshSource* source() const { return source_; }

  void setSource(MeshSource* source);

  double reveal() const { return reveal_; }

  void setReveal(double reveal);

  double wireframe() const { return wireframe_; }

  void setWireframe(double amount);

  double built() const { return built_; }

  void setBuilt(double triangles);

  double edges() const { return static_cast<double>(sketch_.edges); }

  void setEdges(double opacity) { set(sketch_.edges, opacity); }

  double cloud() const { return static_cast<double>(sketch_.cloud); }

  void setCloud(double opacity) { set(sketch_.cloud, opacity); }

  double settled() const { return static_cast<double>(sketch_.settled); }

  void setSettled(double part) { set(sketch_.settled, part); }

  double scan() const { return static_cast<double>(sketch_.scan); }

  void setScan(double height) { set(sketch_.scan, height); }

  Sketch::Look sketch() const;

 Q_SIGNALS:
  void sourceChanged();
  void lookChanged();

 protected:
  QQuickRhiItemRenderer* createRenderer() override;

 private:
  void meshChanged();
  void set(float& value, double to);

  QPointer<MeshSource> source_;
  double reveal_ = 1;
  double wireframe_ = 0;
  double built_ = 1e18;
  Sketch::Look sketch_;
  bool wasEmpty_ = true;
};

}  // namespace peek
