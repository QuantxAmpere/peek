#pragma once

#include <QColor>
#include <QString>
#include <array>
#include <memory>
#include <stop_token>
#include <vector>

#include "theme/Palette.hpp"
#include "viewers/gcode/GcodeModel.hpp"

namespace peek {

// What the colors of the lines mean.
enum class GcodeColorMode : std::uint8_t { kType, kSpeed, kFlow, kHeight, kWidth, kFan, kTool, kLayerTime };

constexpr int kGcodeColorModes = 8;

QString colorModeName(GcodeColorMode mode);
QString colorModeUnit(GcodeColorMode mode);

// For each line four bytes that the shader reads: its type, then its place in the palette before and after a
// change of colors.
struct GcodeLook {
  using Values = std::vector<std::uint32_t>;

  std::vector<std::shared_ptr<const Values>> chunks;
  std::vector<std::shared_ptr<const Values>> sketch;
  GcodeColorMode mode = GcodeColorMode::kType;
  float low = 0;  // what the ends of the gradient stand for
  float high = 0;

  static GcodeLook make(const GcodeModel& model, GcodeColorMode before, GcodeColorMode now,
                        const std::stop_token& stop);
  // As long as nothing else was chosen.
  static Values byType(const GcodeChunk& chunk);
};

using GcodePalette = std::array<QRgb, 256>;

QColor colorOf(LineType type, const Palette& theme);
// The colors that the numbers in GcodeLook stand for.
GcodePalette makePalette(GcodeColorMode mode, const Palette& theme, const std::vector<QRgb>& filaments);

}  // namespace peek
