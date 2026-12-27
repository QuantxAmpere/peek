#pragma once

#include <stop_token>

#include "viewers/gcode/GcodeModel.hpp"

namespace peek {

// More lines than the graphics card can draw at the full frame rate.
constexpr std::int64_t kManyLines = 1'500'000;

// Joins short lines that go almost straight on, so that about kManyLines are left at most. Curves consist of
// tiny lines, which no one can tell apart from some distance.
void addSketch(GcodeModel& model, const std::stop_token& stop);

// One step of it, for tests: joined lines are at most `tolerance` away from where they were.
GcodeChunk simplify(const GcodeChunk& chunk, float tolerance);

}  // namespace peek
