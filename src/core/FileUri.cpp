#include "core/FileUri.hpp"

#include <QFile>

namespace peek {
namespace {

constexpr QByteArrayView kScheme = "file://";

}  // namespace

QByteArray uriFromPath(const QByteArray& absolutePath) {
  // Everything that g_filename_to_uri() leaves alone.
  return kScheme.toByteArray() + absolutePath.toPercentEncoding("!$&'()*+,;=:@/-._~");
}

std::optional<QByteArray> pathFromUri(const QByteArray& uri) {
  if (!uri.startsWith(kScheme)) return std::nullopt;
  const qsizetype slash = uri.indexOf('/', kScheme.size());
  if (slash < 0) return std::nullopt;
  QByteArray path = QByteArray::fromPercentEncoding(uri.mid(slash));
  if (path.contains('\0')) return std::nullopt;
  return path;
}

QString displayName(const QByteArray& uri) {
  QByteArray whole = QByteArray::fromPercentEncoding(uri);
  while (whole.size() > 1 && whole.endsWith('/'))
    whole.chop(1);
  const QByteArray name = whole.mid(whole.lastIndexOf('/') + 1);
  return QFile::decodeName(name.isEmpty() ? whole : name);
}

}  // namespace peek
