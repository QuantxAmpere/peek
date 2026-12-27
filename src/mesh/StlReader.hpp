#pragma once

#include <QByteArray>
#include <stop_token>

#include "core/Error.hpp"
#include "mesh/Mesh.hpp"

namespace peek {

// Reads an STL file, binary or text, on several threads. The normals in it are often wrong, so they are
// computed.
Result<Mesh> readStl(const QByteArray& path, const std::stop_token& stop);

}  // namespace peek
