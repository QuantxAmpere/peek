#pragma once

#include <QByteArrayView>
#include <QJsonObject>
#include <cstdint>

namespace peek {

// CLOCK_MONOTONIC in nanoseconds, the clock of all times in the protocol and the trace.
std::int64_t monotonicNs();

// Writes one line of JSON per event to the file in PEEK_TRACE. Does nothing without it. Any thread may call
// it.
namespace trace {
bool enabled();
void event(QByteArrayView name, const QJsonObject& fields = {});
void eventAt(QByteArrayView name, std::int64_t timeNs, const QJsonObject& fields = {});
}  // namespace trace

}  // namespace peek
