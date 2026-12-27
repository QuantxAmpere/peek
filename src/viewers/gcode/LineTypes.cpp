#include "viewers/gcode/LineTypes.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace peek {
namespace {

using enum LineType;

// OrcaSlicer and Bambu Studio, then PrusaSlicer, then Cura.
constexpr std::array kNames = {
    std::pair{std::string_view("Outer wall"), kOuterWall},
    std::pair{std::string_view("External perimeter"), kOuterWall},
    std::pair{std::string_view("WALL-OUTER"), kOuterWall},
    std::pair{std::string_view("Inner wall"), kInnerWall},
    std::pair{std::string_view("Perimeter"), kInnerWall},
    std::pair{std::string_view("WALL-INNER"), kInnerWall},
    std::pair{std::string_view("Overhang wall"), kOverhang},
    std::pair{std::string_view("Overhang perimeter"), kOverhang},
    std::pair{std::string_view("Sparse infill"), kSparseInfill},
    std::pair{std::string_view("Internal infill"), kSparseInfill},
    std::pair{std::string_view("FILL"), kSparseInfill},
    std::pair{std::string_view("Internal solid infill"), kSolidInfill},
    std::pair{std::string_view("Bottom surface"), kSolidInfill},
    std::pair{std::string_view("Solid infill"), kSolidInfill},
    std::pair{std::string_view("SKIN"), kSolidInfill},
    std::pair{std::string_view("Top surface"), kTop},
    std::pair{std::string_view("Top solid infill"), kTop},
    std::pair{std::string_view("Ironing"), kTop},
    std::pair{std::string_view("Bridge"), kBridge},
    std::pair{std::string_view("Internal Bridge"), kBridge},
    std::pair{std::string_view("Bridge infill"), kBridge},
    std::pair{std::string_view("Internal bridge infill"), kBridge},
    std::pair{std::string_view("Gap infill"), kGap},
    std::pair{std::string_view("Gap fill"), kGap},
    std::pair{std::string_view("Support"), kSupport},
    std::pair{std::string_view("Support interface"), kSupport},
    std::pair{std::string_view("Support transition"), kSupport},
    std::pair{std::string_view("Support material"), kSupport},
    std::pair{std::string_view("Support material interface"), kSupport},
    std::pair{std::string_view("SUPPORT"), kSupport},
    std::pair{std::string_view("SUPPORT-INTERFACE"), kSupport},
    std::pair{std::string_view("Skirt"), kSkirt},
    std::pair{std::string_view("Brim"), kSkirt},
    std::pair{std::string_view("Skirt/Brim"), kSkirt},
    std::pair{std::string_view("SKIRT"), kSkirt},
    std::pair{std::string_view("Prime tower"), kSkirt},
    std::pair{std::string_view("Wipe tower"), kSkirt},
    std::pair{std::string_view("PRIME-TOWER"), kSkirt},
};

}  // namespace

LineType lineTypeFrom(std::string_view name) {
  const auto* found = std::ranges::find(kNames, name, &std::pair<std::string_view, LineType>::first);
  return found == kNames.end() ? kOther : found->second;
}

QString lineTypeName(LineType type) {
  switch (type) {
    case kOuterWall:
      return QStringLiteral("Outer wall");
    case kInnerWall:
      return QStringLiteral("Inner wall");
    case kOverhang:
      return QStringLiteral("Overhang");
    case kSparseInfill:
      return QStringLiteral("Sparse infill");
    case kSolidInfill:
      return QStringLiteral("Solid infill");
    case kTop:
      return QStringLiteral("Top surface");
    case kBridge:
      return QStringLiteral("Bridge");
    case kGap:
      return QStringLiteral("Gap infill");
    case kSupport:
      return QStringLiteral("Support");
    case kSkirt:
      return QStringLiteral("Skirt, brim, tower");
    case kOther:
      return QStringLiteral("Other");
  }
  return {};
}

}  // namespace peek
