#pragma once

#include <QByteArray>
#include <QString>

#include "core/Error.hpp"

namespace peek {

// Turns a CAD model (STEP, IGES, BREP) into a mesh, and tells the daemon as soon as a part of it is there.
// Those parts go into `<output>.stream`, one mesh after the other: first the edges, then groups of faces.
class CadConverter {
 public:
  static Result<void> convert(const QByteArray& path, const QString& output);
};

}  // namespace peek
