#pragma once

#include <QString>

#include "core/Error.hpp"
#include "mesh/Mesh.hpp"

namespace peek {

// A mesh as it is in memory, in a file: how peek-worker hands it over, and what the cache keeps.
class MeshFile {
 public:
  static constexpr int kVersion = 1;

  static bool write(const QString& path, const Mesh& mesh);
  // Maps the file. Nobody writes to it any more, because it gets its name only when it is complete.
  static Result<Mesh> open(const QString& path);
};

}  // namespace peek
