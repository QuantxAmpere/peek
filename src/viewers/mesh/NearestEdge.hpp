#pragma once

#include <QVector3D>
#include <span>
#include <stop_token>
#include <vector>

#include "scene/MeshSource.hpp"

namespace peek {

// Finds the edge that is nearest to a point, among very many.
class NearestEdge {
 public:
  // `edges` are pairs of points. What is found is exact to about a hundredth of the size of the whole.
  explicit NearestEdge(std::span<const QVector3D> edges);

  QVector3D to(QVector3D point) const;

  // One cloud out of several, whose points know where they belong. Empty if it was stopped.
  static Cloud settle(const MeshSource::Clouds& clouds, std::span<const QVector3D> edges,
                      const std::stop_token& stop);

 private:
  void sort(std::size_t from, std::size_t to, int axis);
  void search(QVector3D point, std::size_t from, std::size_t to, int axis, std::size_t& best,
              float& bestDistance) const;

  std::vector<QVector3D> tree_;  // a k-d tree: the middle of every range divides it along one axis
};

}  // namespace peek
