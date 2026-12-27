#include "viewers/gcode/GcodeColors.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <thread>

#include "core/Parallel.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

struct Range {
  float low = std::numeric_limits<float>::max();
  float high = std::numeric_limits<float>::lowest();

  void add(float value) {
    low = std::min(low, value);
    high = std::max(high, value);
  }
};

bool isGradient(GcodeColorMode mode) {
  return mode != GcodeColorMode::kType && mode != GcodeColorMode::kTool;
}

class Values {
 public:
  explicit Values(const GcodeModel& model) : model_(model) {}

  float of(GcodeColorMode mode, const GcodeLine& line, const GcodeLineFacts& facts) const {
    switch (mode) {
      case GcodeColorMode::kType:
        return static_cast<float>(facts.type);
      case GcodeColorMode::kSpeed:
        return static_cast<float>(facts.speed) / 10;
      case GcodeColorMode::kFlow:
        return static_cast<float>(facts.flow) / 100;
      case GcodeColorMode::kHeight:
        return static_cast<float>(line.height) / 1000;
      case GcodeColorMode::kWidth:
        return static_cast<float>(line.width) / 1000;
      case GcodeColorMode::kFan:
        return static_cast<float>(facts.fan);
      case GcodeColorMode::kTool:
        return static_cast<float>(facts.tool);
      case GcodeColorMode::kLayerTime: {
        const GcodeLayer& layer = model_.layers[std::min<std::size_t>(facts.layer, model_.layers.size() - 1)];
        return layer.end - layer.start;
      }
    }
    return 0;
  }

  Range range(GcodeColorMode mode, int threads) const {
    if (!isGradient(mode)) return {.low = 0, .high = 255};
    std::vector<Range> parts(model_.chunks.size());
    inParallel(static_cast<int>(parts.size()), threads, [&](int index) {
      const auto at = static_cast<std::size_t>(index);
      const GcodeChunk& chunk = *model_.chunks[at];
      Range range;
      for (std::size_t i = 0; i < chunk.lines.size(); ++i) {
        if (chunk.facts[i].type != LineType::kOther) range.add(of(mode, chunk.lines[i], chunk.facts[i]));
      }
      parts[at] = range;
    });
    Range all;
    for (const Range& part : parts) {
      if (part.low > part.high) continue;
      all.add(part.low);
      all.add(part.high);
    }
    return all.low <= all.high ? all : Range{.low = 0, .high = 0};
  }

 private:
  const GcodeModel& model_;
};

std::uint32_t place(float value, const Range& range) {
  if (range.high <= range.low) return 0;
  return static_cast<std::uint32_t>(
      std::lround(std::clamp((value - range.low) / (range.high - range.low), 0.0F, 1.0F) * 255));
}

}  // namespace

QString colorModeName(GcodeColorMode mode) {
  switch (mode) {
    case GcodeColorMode::kType:
      return u"Type"_s;
    case GcodeColorMode::kSpeed:
      return u"Speed"_s;
    case GcodeColorMode::kFlow:
      return u"Flow"_s;
    case GcodeColorMode::kHeight:
      return u"Height"_s;
    case GcodeColorMode::kWidth:
      return u"Width"_s;
    case GcodeColorMode::kFan:
      return u"Fan"_s;
    case GcodeColorMode::kTool:
      return u"Filament"_s;
    case GcodeColorMode::kLayerTime:
      return u"Layer time"_s;
  }
  return {};
}

QString colorModeUnit(GcodeColorMode mode) {
  switch (mode) {
    case GcodeColorMode::kSpeed:
      return u"mm/s"_s;
    case GcodeColorMode::kFlow:
      return u"mm³/s"_s;
    case GcodeColorMode::kHeight:
    case GcodeColorMode::kWidth:
      return u"mm"_s;
    case GcodeColorMode::kFan:
      return u"%"_s;
    case GcodeColorMode::kLayerTime:
      return u"s"_s;
    case GcodeColorMode::kType:
    case GcodeColorMode::kTool:
      break;
  }
  return {};
}

GcodeLook::Values GcodeLook::byType(const GcodeChunk& chunk) {
  Values values;
  values.reserve(chunk.facts.size());
  for (const GcodeLineFacts& facts : chunk.facts) {
    const auto type = static_cast<std::uint32_t>(facts.type);
    values.push_back(type | (type << 8U) | (type << 16U));
  }
  return values;
}

GcodeLook GcodeLook::make(const GcodeModel& model, GcodeColorMode before, GcodeColorMode now,
                          const std::stop_token& stop) {
  const int threads = std::max(1, static_cast<int>(std::thread::hardware_concurrency()) / 2);
  const peek::Values values(model);
  const Range was = values.range(before, threads);
  const Range is = values.range(now, threads);
  GcodeLook look;
  look.mode = now;
  look.low = is.low;
  look.high = is.high;
  const auto fill = [&](const GcodeChunks& from, std::vector<std::shared_ptr<const Values>>& to) {
    to.resize(from.size());
    inParallel(static_cast<int>(from.size()), threads, [&](int index) {
      if (stop.stop_requested()) return;
      const auto at = static_cast<std::size_t>(index);
      const GcodeChunk& chunk = *from[at];
      auto bytes = std::make_shared<Values>(chunk.lines.size());
      for (std::size_t i = 0; i < chunk.lines.size(); ++i) {
        const GcodeLine& line = chunk.lines[i];
        const GcodeLineFacts& facts = chunk.facts[i];
        (*bytes)[i] = static_cast<std::uint32_t>(facts.type) |
                      (place(values.of(before, line, facts), was) << 8U) |
                      (place(values.of(now, line, facts), is) << 16U);
      }
      to[at] = std::move(bytes);
    });
  };
  fill(model.chunks, look.chunks);
  fill(model.sketch, look.sketch);
  return look;
}

// These are the colors of the terminal, so they are only used on its background.
QColor colorOf(LineType type, const Palette& theme) {
  static constexpr std::array<std::size_t, kLineTypes> kColors = {3, 11, 4, 1, 5, 9, 12, 7, 2, 6, 8};
  return theme.code[kColors[static_cast<std::size_t>(type)]];
}

GcodePalette makePalette(GcodeColorMode mode, const Palette& theme, const std::vector<QRgb>& filaments) {
  GcodePalette palette{};
  if (mode == GcodeColorMode::kType) {
    for (std::size_t i = 0; i < palette.size(); ++i)
      palette[i] = colorOf(static_cast<LineType>(std::min<std::size_t>(i, kLineTypes - 1)), theme).rgb();
    return palette;
  }
  if (mode == GcodeColorMode::kTool) {
    static constexpr std::array<std::size_t, 6> kColors = {3, 4, 2, 5, 1, 6};
    for (std::size_t i = 0; i < palette.size(); ++i) {
      const bool isKnown = i < filaments.size() && filaments[i] != 0;
      palette[i] = isKnown ? filaments[i] : theme.code[kColors[i % kColors.size()]].rgb();
    }
    return palette;
  }
  // From cold to hot.
  const std::array<QColor, 5> stops = {theme.code[4], theme.code[6], theme.code[2], theme.code[3],
                                       theme.code[1]};
  for (std::size_t i = 0; i < palette.size(); ++i) {
    const double at = static_cast<double>(i) / 255 * static_cast<double>(stops.size() - 1);
    const auto left = std::min(static_cast<std::size_t>(at), stops.size() - 2);
    palette[i] = mixColors(stops[left], stops[left + 1], at - static_cast<double>(left)).rgb();
  }
  return palette;
}

}  // namespace peek
