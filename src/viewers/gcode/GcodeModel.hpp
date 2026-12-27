#pragma once

#include <QByteArray>
#include <QColor>
#include <QString>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "mesh/Bounds.hpp"

namespace peek {

// What a line is good for, the same for all slicers.
enum class LineType : std::uint8_t {
  kOuterWall,
  kInnerWall,
  kOverhang,
  kSparseInfill,
  kSolidInfill,
  kTop,
  kBridge,
  kGap,
  kSupport,
  kSkirt,
  kOther,  // the purge line, for example
};

constexpr int kLineTypes = 11;

// One straight line of plastic, as the graphics card gets it. Times are seconds since the start of the print.
struct GcodeLine {
  std::array<float, 3> from{};  // the middle of the plastic, not where the nozzle is
  std::array<float, 3> to{};
  std::uint16_t width = 0;  // in 1/1000 mm
  std::uint16_t height = 0;
  float start = 0;
  float duration = 0;

  float end() const { return start + duration; }
};

static_assert(sizeof(GcodeLine) == 36);

// What the colors can show, besides what is in GcodeLine.
struct GcodeLineFacts {
  LineType type = LineType::kOther;
  std::uint8_t tool = 0;
  std::uint8_t fan = 0;     // percent
  std::uint16_t speed = 0;  // in 1/10 mm/s
  std::uint16_t flow = 0;   // in 1/100 mm³/s
  std::uint16_t layer = 0;
};

// A move without plastic.
struct GcodeTravel {
  std::array<float, 3> from{};
  std::array<float, 3> to{};
  float start = 0;
  float duration = 0;
};

struct GcodeLayer {
  float z = 0;  // of the nozzle
  float height = 0;
  float start = 0;
  float end = 0;
  std::int64_t firstLine = 0;
  std::int64_t lines = 0;
};

// Some lines in the order in which they are printed. Goes to the graphics card in one piece.
struct GcodeChunk {
  std::vector<GcodeLine> lines;
  std::vector<GcodeLineFacts> facts;  // as many as lines
  std::vector<GcodeTravel> travels;
  Bounds bounds;  // of the lines

  std::int64_t memoryCost() const {
    return static_cast<std::int64_t>((lines.capacity() * sizeof(GcodeLine)) +
                                     (facts.capacity() * sizeof(GcodeLineFacts)) +
                                     (travels.capacity() * sizeof(GcodeTravel)));
  }
};

using GcodeChunks = std::vector<std::shared_ptr<const GcodeChunk>>;

// What the slicer says about the print, in comments.
struct GcodeComments {
  QString slicer;      // "OrcaSlicer 2.3.2"
  double seconds = 0;  // 0: not known
  double grams = 0;
  double millimeters = 0;  // of filament
  double cost = 0;
  double filamentDiameter = 1.75;
  std::array<float, 4> bed{};  // left, front, right, back; all 0 if not known
  std::vector<QRgb> filaments;

  bool hasBed() const { return bed[2] > bed[0] && bed[3] > bed[1]; }

  static GcodeComments read(const QByteArray& text);
};

// The part of a print that has been read so far.
struct GcodeModel {
  struct Share {
    double seconds = 0;
    std::int64_t lines = 0;
  };

  GcodeChunks chunks;
  GcodeChunks sketch;     // the same chunks with fewer lines, for large prints; empty if not needed
  float sketchError = 0;  // how far its lines can be away from the real ones, in mm
  std::vector<GcodeLayer> layers;
  std::array<Share, kLineTypes> shares{};
  Bounds bounds;  // without LineType::kOther
  std::int64_t lines = 0;
  float seconds = 0;  // what it takes by our own calculation
  double volume = 0;  // mm³
  int tools = 1;
  bool isDone = false;

  std::int64_t memoryCost() const;
};

}  // namespace peek
