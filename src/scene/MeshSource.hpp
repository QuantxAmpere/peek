#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <memory>
#include <vector>

#include "mesh/Mesh.hpp"
#include "scene/Cloud.hpp"

namespace peek {

// What a document hands to its MeshItem. A mesh that takes a while to make comes in pieces: first some points
// of it, then its edges, then group after group of its triangles.
class MeshSource : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")
  Q_PROPERTY(double triangles READ triangles NOTIFY changed)  // that are there already
  Q_PROPERTY(bool hasEdges READ hasEdges NOTIFY changed)
  Q_PROPERTY(bool hasCloud READ hasCloud NOTIFY changed)
  Q_PROPERTY(bool cloudKnowsEdges READ cloudKnowsEdges NOTIFY changed)

 public:
  using Meshes = std::vector<std::shared_ptr<const Mesh>>;
  using Clouds = std::vector<std::shared_ptr<const Cloud>>;

  using QObject::QObject;

  // All of it. Null while something is missing.
  const std::shared_ptr<const Mesh>& mesh() const { return mesh_; }

  const Meshes& groups() const { return groups_; }

  const std::shared_ptr<const Mesh>& edges() const { return edges_; }

  const Clouds& clouds() const { return clouds_; }

  // Of the best that is there. Empty if there is nothing.
  Bounds bounds() const;

  double triangles() const;

  bool hasEdges() const { return edges_ != nullptr; }

  bool hasCloud() const { return !clouds_.empty(); }

  bool cloudKnowsEdges() const { return cloudKnowsEdges_; }

  void addCloud(Cloud cloud);
  // Replaces the cloud by one whose points know where they belong.
  void settleCloud(Cloud cloud);
  void setEdges(std::shared_ptr<const Mesh> edges);
  void addGroup(std::shared_ptr<const Mesh> group);
  // Groups that are there already stay, because they are on the graphics card.
  void setMesh(std::shared_ptr<const Mesh> mesh);

 Q_SIGNALS:
  void changed();

 private:
  std::shared_ptr<const Mesh> mesh_;
  Meshes groups_;
  std::shared_ptr<const Mesh> edges_;
  Clouds clouds_;
  Bounds ofCloud_;
  Bounds ofGroups_;
  bool cloudKnowsEdges_ = false;
};

}  // namespace peek
