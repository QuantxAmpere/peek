#pragma once

#include <QFile>
#include <QString>
#include <cstdint>
#include <optional>

#include "core/Error.hpp"
#include "mesh/Mesh.hpp"

namespace peek {

// A mesh as it is in memory, in a file: how peek-worker hands it over, and what the cache keeps.
class MeshFile {
 public:
  static constexpr int kVersion = 2;

  // A part of a file that holds several meshes one after the other.
  struct Block {
    std::int64_t offset = 0;
    std::int64_t size = 0;
  };

  static bool write(const QString& path, const Mesh& mesh);
  // Behind what is in the file already.
  static std::optional<Block> append(QFile& file, const Mesh& mesh);
  // Maps the file. Nobody writes to it any more, because it gets its name only when it is complete.
  static Result<Mesh> open(const QString& path);
  static Result<Mesh> open(const QString& path, const Block& block);
};

}  // namespace peek
