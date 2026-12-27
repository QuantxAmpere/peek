#include "scene/MeshSource.hpp"

#include <numeric>

namespace peek {

Bounds MeshSource::bounds() const {
  if (mesh_) return mesh_->bounds;
  if (edges_) {
    Bounds both = edges_->bounds;
    both.add(ofGroups_);
    return both;
  }
  return ofGroups_.isEmpty() ? ofCloud_ : ofGroups_;
}

double MeshSource::triangles() const {
  return std::accumulate(groups_.begin(), groups_.end(), 0.0, [](double sum, const auto& group) {
    return sum + static_cast<double>(group->triangles());
  });
}

void MeshSource::addCloud(Cloud cloud) {
  if (cloud.points.empty()) return;
  ofCloud_.add(cloud.bounds);
  clouds_.push_back(std::make_shared<const Cloud>(std::move(cloud)));
  Q_EMIT changed();
}

void MeshSource::settleCloud(Cloud cloud) {
  clouds_ = {std::make_shared<const Cloud>(std::move(cloud))};
  cloudKnowsEdges_ = true;
  Q_EMIT changed();
}

void MeshSource::setEdges(std::shared_ptr<const Mesh> edges) {
  edges_ = std::move(edges);
  Q_EMIT changed();
}

void MeshSource::addGroup(std::shared_ptr<const Mesh> group) {
  ofGroups_.add(group->bounds);
  groups_.push_back(std::move(group));
  Q_EMIT changed();
}

void MeshSource::setMesh(std::shared_ptr<const Mesh> mesh) {
  mesh_ = std::move(mesh);
  if (groups_.empty()) groups_ = {mesh_};
  if (!edges_ && !mesh_->edges.empty()) edges_ = mesh_;
  Q_EMIT changed();
}

}  // namespace peek
