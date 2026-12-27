#pragma once

#include <QByteArrayList>

namespace peek {

// Everything that `peek` does when it is not the daemon. Returns the exit code.
int runCommandLine(const QByteArrayList& arguments);

}  // namespace peek
