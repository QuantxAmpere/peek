#pragma once

#include <string_view>

namespace peek {

// How many millimeters the unit of a 3MF or AMF file is.
constexpr double millimetersPer(std::string_view unit) {
  if (unit == "micron") return 0.001;
  if (unit == "centimeter") return 10;
  if (unit == "inch") return 25.4;
  if (unit == "foot" || unit == "feet") return 304.8;
  if (unit == "meter") return 1000;
  return 1;
}

}  // namespace peek
