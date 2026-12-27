#pragma once

#include <cstdint>

namespace peek {

// Reads a number like "-12.5" or ".8" and moves behind it. There is no exponent in G-code: "X1E2" are two
// numbers. False if there is none.
inline bool readNumber(const char*& at, const char* end, double& number) {
  static constexpr double kParts[] = {1, 1e-1, 1e-2, 1e-3, 1e-4, 1e-5, 1e-6, 1e-7, 1e-8, 1e-9};
  const char* now = at;
  const bool isNegative = now != end && *now == '-';
  if (now != end && (*now == '-' || *now == '+')) ++now;
  std::int64_t digits = 0;
  int behind = 0;
  int count = 0;
  bool isBehind = false;
  for (; now != end; ++now) {
    if (*now == '.' && !isBehind) {
      isBehind = true;
    } else if (*now >= '0' && *now <= '9') {
      ++count;
      if (behind == 9 || digits > 1'000'000'000'000) continue;
      digits = (digits * 10) + (*now - '0');
      if (isBehind) ++behind;
    } else {
      break;
    }
  }
  if (count == 0) return false;
  number = static_cast<double>(digits) * kParts[behind];
  if (isNegative) number = -number;
  at = now;
  return true;
}

}  // namespace peek
