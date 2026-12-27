#pragma once

#include <QByteArray>
#include <cstdint>
#include <optional>
#include <stop_token>

#include "core/Error.hpp"
#include "core/FileInfo.hpp"
#include "viewers/image/ImageEdits.hpp"

namespace peek {

struct SaveRequest {
  QByteArray from;
  QByteArray to;
  ImageEdit edit;
  // Of the file that is going to be replaced, when it was opened. Without one, whatever is there gets
  // replaced.
  std::optional<FileKey> known;
  bool isNew = false;  // there must not be a file with this name yet
};

enum class SaveResult : std::uint8_t {
  kSaved,
  kSavedWithoutFacts,  // the format has no place for what the camera has written into the original
  // Nothing was written, because
  kHasChanged,  // the file is another one by now
  kIsReadOnly,  // the format of the file can only be read
};

// Applies the edit to the whole image and writes it: all of it or nothing.
Result<SaveResult> saveImage(const SaveRequest& request, const std::stop_token& stop);

// Whether an image can be written with this name ("jpg"), or in the format of this content.
bool canWriteImage(const QByteArray& format);

// "photo-edited.jpg" for "photo.jpg", with a format that can be written.
QString editedName(const QString& name, bool hasAlpha);

}  // namespace peek
