#pragma once

#include <QByteArray>
#include <functional>
#include <stop_token>

#include "core/Error.hpp"
#include "viewers/gcode/GcodeModel.hpp"

namespace peek {

// Follows all moves of a printer. Lines that make no sense are left out, they do not end it.
class GcodeParser {
 public:
  using Publish = std::function<void(const GcodeModel& model, double progress)>;

  GcodeParser(const QByteArray& text, const GcodeComments& comments, std::stop_token stop);

  // Calls `publish` now and then with what is there so far.
  Result<GcodeModel> parse(const Publish& publish);

 private:
  struct Point {
    double x = 0;
    double y = 0;
    double z = 0;
  };

  // The letters of one command that matter here.
  struct Words {
    double value[26] = {};
    std::uint32_t known = 0;

    bool has(char letter) const { return ((known >> static_cast<unsigned int>(letter - 'A')) & 1U) != 0; }

    double at(char letter, double otherwise = 0) const {
      return has(letter) ? value[letter - 'A'] : otherwise;
    }
  };

  enum class LayerMark : std::uint8_t { kNone, kComment };

  bool run(const Publish& publish);
  void readLine(const char* at, const char* end);
  void readComment(const char* at, const char* end);
  void readCommand(char letter, int number, const Words& words);
  void readLimit(const char* at, const char* end);
  static Words readWords(const char*& at, const char* end);

  Point target(const Words& words) const;
  double extrusion(const Words& words);
  void move(const Words& words);
  void arc(const Words& words, bool isClockwise);
  void lineTo(const Point& to, double plastic, bool isFeed);
  double timeFor(const Point& to, double distance);
  void beginLayer();
  void addLine(const Point& to, double distance, double plastic, double start, double seconds);
  void closeChunk();

  const QByteArray& text_;
  GcodeComments comments_;
  std::stop_token stop_;
  GcodeModel model_;
  std::shared_ptr<GcodeChunk> chunk_;
  Bounds allBounds_;  // of LineType::kOther, for files that say nothing else
  LayerMark mark_ = LayerMark::kNone;
  bool isCut_ = false;       // for a mill or a laser: there is no plastic, moves with G1 are what counts
  bool isLayerDue_ = false;  // a comment has announced the next one
  bool hasSeenMark_ = false;
  bool hasRealLines_ = false;  // in the current layer, more than what comes before the print

  Point position_;
  Point origin_;  // where the zeros of the coordinates are
  double plasticAt_ = 0;
  bool isAbsolute_ = true;
  bool isPlasticAbsolute_ = true;
  double unit_ = 1;
  double feed_ = 1500.0 / 60;  // mm/s
  double acceleration_ = 3000;
  Point velocity_;
  double time_ = 0;

  LineType type_ = LineType::kOther;
  double width_ = 0;  // 0: not said
  double height_ = 0;
  double layerZ_ = 0;
  double layerHeight_ = 0.2;
  double plasticArea_ = 0;
  int tool_ = 0;
  int fan_ = 0;
};

// Where the print will be, from some samples of the file. Takes a few milliseconds.
Bounds guessBounds(const QByteArray& text);

}  // namespace peek
