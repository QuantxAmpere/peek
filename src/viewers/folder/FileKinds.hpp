#pragma once

#include <QByteArrayView>
#include <array>
#include <cstddef>
#include <cstdint>

namespace peek {

enum class FileKind : std::uint8_t { kImage, kVideo, kAudio, kDocument, kCode, kArchive, kOther };

constexpr std::size_t kFileKinds = 7;

// By the extension alone, because it is asked for millions of files.
FileKind kindOf(QByteArrayView name);

const char* kindName(FileKind kind);  // "Images"

}  // namespace peek
