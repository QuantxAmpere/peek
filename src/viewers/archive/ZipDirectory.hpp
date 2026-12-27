#pragma once

#include <QByteArray>
#include <functional>
#include <stop_token>

#include "core/Error.hpp"
#include "viewers/archive/ArchiveTree.hpp"

namespace peek {

// Reads the list at the end of a ZIP file, and nothing else of it. libarchive goes to every single file in it
// as well, and does not say how large they are packed.
//
// Hands over names in UTF-8. Returns false from `add` to stop.
Result<void> readZipDirectory(
    int file, const std::stop_token& stop,
    const std::function<bool(const QByteArray& name, const ArchiveEntry& entry)>& add);

}  // namespace peek
