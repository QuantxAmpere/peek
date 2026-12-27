#pragma once

#include <QByteArray>
#include <QString>
#include <optional>

// Names of files are bytes, not text. Between processes they travel as file:// URIs, written the way GLib
// writes them, so that the same file always has the same URI.
namespace peek {

QByteArray uriFromPath(const QByteArray& absolutePath);

// Nothing if the URI has another scheme than file:// or is broken.
std::optional<QByteArray> pathFromUri(const QByteArray& uri);

// The last part of the URI, decoded for display.
QString displayName(const QByteArray& uri);

}  // namespace peek
