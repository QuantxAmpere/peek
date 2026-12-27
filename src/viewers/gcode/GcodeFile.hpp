#pragma once

#include <QByteArray>
#include <QStringList>
#include <stop_token>

#include "core/Error.hpp"

namespace peek {

// The text of a G-code file, or of one plate in a .gcode.3mf.
struct GcodeFile {
  QByteArray text;
  QStringList plates;  // their names in the archive; empty for a plain file
  QString plate;       // the one that `text` is from

  // `plate` may be empty: the first one.
  static Result<GcodeFile> read(const QByteArray& path, const QString& plate, const std::stop_token& stop);
};

}  // namespace peek
