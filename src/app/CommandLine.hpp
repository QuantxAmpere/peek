#pragma once

#include <QByteArrayList>

namespace peek {

// Everything that `peek` does when it is not the daemon. Returns the exit code.
int runCommandLine(const QByteArrayList& arguments);

// The address of a file as it was typed. Works on bytes all the way, because names of files need not be text.
QByteArray uriOf(const QByteArray& argument);

}  // namespace peek
