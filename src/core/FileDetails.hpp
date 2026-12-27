#pragma once

#include <QVariantList>

#include "core/FileInfo.hpp"

namespace peek {

// What the file system knows about a file, in words: rows of {label, value}. Looks up names of users, so only
// call it in a job.
QVariantList describeFile(const FileInfo& info);

void addDetail(QVariantList& rows, const QString& label, const QString& value);

}  // namespace peek
