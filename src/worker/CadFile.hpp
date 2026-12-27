#pragma once

#include <QByteArray>
#include <TDocStd_Document.hxx>

#include "core/Error.hpp"

namespace peek {

// Reads a CAD file with its parts and colors. Reports how far it is.
Result<Handle(TDocStd_Document)> readCadFile(const QByteArray& path);

}  // namespace peek
