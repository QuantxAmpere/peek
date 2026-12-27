#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>

#include "core/JsonFile.hpp"

namespace peek {

// Where someone was in a file, by its path, so that it also works for a new version of the file. Remembers
// the 500 files that were moved in last.
class Positions {
 public:
  Positions(JobPool& jobs, QString path) : file_(jobs, std::move(path)) {}

  // Empty if there is none.
  QJsonObject find(const QByteArray& path) const;
  void remember(const QByteArray& path, QJsonObject place);

 private:
  JsonFile file_;
};

}  // namespace peek
