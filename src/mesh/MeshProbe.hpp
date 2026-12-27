#pragma once

#include <QVector3D>
#include <optional>

#include "mesh/Mesh.hpp"

namespace peek {

// Looks along a line of sight, which does not have to have the length 1. The first face of the model that it
// hits, if the model has any.
std::optional<MeshFace> faceAt(const Mesh& mesh, QVector3D eye, QVector3D direction);

}  // namespace peek
