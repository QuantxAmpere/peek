#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <memory>

#include "mesh/Mesh.hpp"

namespace peek {

// What a document hands to its MeshItem.
class MeshSource : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")

 public:
  using QObject::QObject;

  const std::shared_ptr<const Mesh>& mesh() const { return mesh_; }

  void setMesh(std::shared_ptr<const Mesh> mesh) {
    mesh_ = std::move(mesh);
    Q_EMIT changed();
  }

 Q_SIGNALS:
  void changed();

 private:
  std::shared_ptr<const Mesh> mesh_;
};

}  // namespace peek
