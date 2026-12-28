#pragma once

#include <QByteArray>
#include <QByteArrayList>
#include <QProcessEnvironment>
#include <QString>
#include <QUrl>
#include <cstdint>

#include "core/Error.hpp"
#include "core/FileInfo.hpp"

// Opens files in their default program.
namespace peek::launcher {

struct Program {
  QString name;            // "Neovim"
  QByteArrayList command;  // with the file in it; bytes, because names of files are
};

// What a file is opened as: whatever it is, or the text that the preview shows of it.
enum class OpenAs : std::uint8_t { kFile, kText };

// The program for a file, ready to start in `terminal` if it needs one. For text that is always a text editor,
// except for web pages, which belong into the browser. Reads desktop files, so only call it in a job.
Result<Program> findProgram(const FileInfo& info, const QString& terminal, OpenAs as = OpenAs::kFile);

// Starts it so that it lives on when the daemon ends.
Result<void> start(const Program& program);

// Opens a link from a document in the browser. Only links into the web and to mail addresses: a document must
// not start anything else. Only call it in a job.
Result<void> openLink(const QUrl& url);

// The parts that can go wrong, for the tests:

// Puts a file into the Exec line of a desktop file.
QByteArrayList expandExec(const QByteArray& exec, const FileInfo& info, const QString& name);
QByteArrayList inTerminal(const QString& terminal, const QByteArrayList& command);
// Without what the wrapper of the package added for peek alone; other programs would load the wrong Qt
// plugins.
QProcessEnvironment cleanEnvironment(QProcessEnvironment environment);

}  // namespace peek::launcher
