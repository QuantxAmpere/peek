#pragma once

#include <QByteArray>
#include <QString>
#include <chrono>

#include "core/Error.hpp"

// The command line's end of the socket. Everything here blocks.
namespace peek::ipc {

// Sends one message to the daemon.
Result<void> send(const QString& socketPath, const QByteArray& message);

// Sends one message and waits for the answer, one line.
Result<QByteArray> ask(const QString& socketPath, const QByteArray& message);

// Starts the daemon, as a service if there is one, and waits until it answers.
bool startDaemon(const QString& socketPath, std::chrono::milliseconds patience);

}  // namespace peek::ipc
