#pragma once

#include <QByteArray>

#include "core/Error.hpp"
#include "mesh/Mesh.hpp"

namespace peek {

// Reads everything that assimp knows and turns it into one mesh, in millimeters and with Z up.
Result<Mesh> readWithAssimp(const QByteArray& path);

}  // namespace peek
