#pragma once

#include <QByteArray>
#include <QString>

namespace peek {

// "Canon EOS R5 · RF50mm F1.2 L USM · 50 mm · f/2.8 · 1/250 s · ISO 100". Empty for images that are not from
// a camera.
QString cameraFacts(const QByteArray& path);

}  // namespace peek
