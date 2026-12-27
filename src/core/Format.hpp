#pragma once

#include <QString>
#include <cstdint>

// Numbers and dates in words, the same everywhere in the interface.
namespace peek {

QString formatSize(std::uint64_t bytes);       // "2.4 MB"
QString formatSizeExact(std::uint64_t bytes);  // "2,412,345 bytes"
QString formatCount(std::uint64_t count);      // "12,345"
QString formatTime(std::int64_t seconds);      // "27 Dec 2026, 14:03", from seconds since 1970
QString formatPermissions(unsigned mode);      // "rw-r--r--", with s, S, t and T for the special bits
QString formatMode(unsigned mode);             // "644" or "4755"

}  // namespace peek
