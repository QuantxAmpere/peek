#pragma once

#include <QVector3D>
#include <optional>

#include "mesh/Mesh.hpp"

namespace peek {

// Looks along a line of sight, which does not have to have the length 1. The first face of the model that it
// hits, if the model has any.
std::optional<MeshFace> faceAt(const Mesh& mesh, QVector3D eye, QVector3D direction);

// The edge that is closest to the line of sight, if it can be seen from there. `reach` is how far beside the line it may be, for
// every length of `direction` that it is away.
std::optional<MeshEdge> edgeAt(const Mesh& mesh, QVector3D eye, QVector3D direction, float reach);

}  // namespace peek
