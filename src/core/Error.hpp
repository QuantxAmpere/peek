#pragma once

#include <QString>
#include <cstdint>
#include <expected>

namespace peek {

struct Error {
  enum class Kind : std::uint8_t {
    kNotFound,
    kNoPermission,
    kEncrypted,
    kBroken,
    kUnsupported,
    kTooLarge,
    kCancelled,  // never shown
    kInternal,
  };

  Kind kind = Kind::kInternal;
  QString detail;  // small print: what the library or the system said

  // The kind that fits an errno of a file operation, with the system's own words as detail.
  static Error fromErrno(int code);
};

template <typename T>
using Result = std::expected<T, Error>;

// One plain sentence for the error card.
QString errorSentence(Error::Kind kind);

}  // namespace peek
