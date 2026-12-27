#pragma once

#include <QImage>
#include <QImageIOHandler>

#include "core/FileInfo.hpp"

namespace peek {

// The picture of the file that Thunar shows, if there is one and it is not older than the file. Null
// otherwise.
QImage desktopThumbnail(const FileInfo& info);

// A small picture that the camera has put into the file. Null if there is none.
QImage embeddedThumbnail(const FileInfo& info, QImageIOHandler::Transformations transformation);

}  // namespace peek
