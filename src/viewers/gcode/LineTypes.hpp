#pragma once

#include <QString>
#include <string_view>

#include "viewers/gcode/GcodeModel.hpp"

namespace peek {

// From what any slicer calls it.
LineType lineTypeFrom(std::string_view name);
QString lineTypeName(LineType type);

}  // namespace peek
