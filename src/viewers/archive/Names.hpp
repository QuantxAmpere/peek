#pragma once

#include <QByteArray>

namespace peek {

enum class OldEncoding : std::uint8_t {
  kLatin1,
  kCp437,  // what DOS wrote, and with it ZIP
};

// Archives rarely say how their names are written. As UTF-8, with a guess if it is not.
QByteArray nameToUtf8(QByteArrayView name, OldEncoding otherwise);

}  // namespace peek
