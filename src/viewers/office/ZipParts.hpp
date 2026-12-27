#pragma once

#include <QByteArray>
#include <QHash>
#include <functional>
#include <limits>
#include <stop_token>

#include "core/Error.hpp"

namespace peek {

// Some of the files in a ZIP archive, unpacked: what Office files consist of.
class ZipParts {
 public:
  using Wanted = std::function<bool(const QByteArray& name)>;

  // Of each file, only about as many bytes as `mostOfEach` from the beginning.
  static Result<ZipParts> read(const QByteArray& path, const Wanted& wanted, const std::stop_token& stop,
                               qint64 mostOfEach = std::numeric_limits<qint64>::max());

  // Empty if it is not there.
  QByteArray find(const QByteArray& name) const { return parts_.value(name); }

  // Where the links of a part lead to, by their id. The names are those of other parts.
  QHash<QString, QByteArray> relations(const QByteArray& part) const;

  // "word/_rels/document.xml.rels" for "word/document.xml".
  static QByteArray relationsOf(const QByteArray& part);

 private:
  QHash<QByteArray, QByteArray> parts_;
};

}  // namespace peek
