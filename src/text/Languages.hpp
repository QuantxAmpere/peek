#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QString>

namespace peek {

// The language of a file by its name, or by the program in its #! line. Empty if it is none of ours.
QByteArray languageOf(const QString& fileName, QByteArrayView firstLine);

// The language that someone means who writes "```c++" or "```sh". Empty if it is none of ours.
QByteArray languageCalled(const QString& name);

}  // namespace peek
