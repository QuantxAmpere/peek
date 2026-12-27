#include "core/Error.hpp"

#include <cerrno>
#include <system_error>

namespace peek {

using Qt::StringLiterals::operator""_s;

Error Error::fromErrno(int code) {
  Kind kind = Kind::kInternal;
  if (code == ENOENT || code == ENOTDIR) kind = Kind::kNotFound;
  if (code == EACCES || code == EPERM) kind = Kind::kNoPermission;
  return {.kind = kind, .detail = QString::fromStdString(std::generic_category().message(code))};
}

QString errorSentence(Error::Kind kind) {
  switch (kind) {
    case Error::Kind::kNotFound:
      return u"This file is not there any more."_s;
    case Error::Kind::kNoPermission:
      return u"You may not read this file."_s;
    case Error::Kind::kEncrypted:
      return u"This file is protected with a password."_s;
    case Error::Kind::kBroken:
      return u"This file is damaged or not what its name says."_s;
    case Error::Kind::kUnsupported:
      return u"There is no preview for this kind of file."_s;
    case Error::Kind::kTooLarge:
      return u"This file is too large for a preview."_s;
    case Error::Kind::kCancelled:
    case Error::Kind::kInternal:
      break;
  }
  return u"Something went wrong while opening this file."_s;
}

}  // namespace peek
