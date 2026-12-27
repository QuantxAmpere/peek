#include "core/Paths.hpp"

#include <QStandardPaths>

namespace peek::paths {

using Qt::StringLiterals::operator""_s;

namespace {

QString below(QStandardPaths::StandardLocation location) {
  return QStandardPaths::writableLocation(location) + u"/peek"_s;
}

}  // namespace

QString config() {
  return below(QStandardPaths::GenericConfigLocation);
}

QString state() {
  return below(QStandardPaths::GenericStateLocation);
}

QString runtime() {
  return below(QStandardPaths::RuntimeLocation);
}

QString socket() {
  return runtime() + u"/socket"_s;
}

}  // namespace peek::paths
