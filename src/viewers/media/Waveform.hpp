#pragma once

#include <QByteArray>
#include <optional>
#include <span>
#include <vector>

namespace peek {

// How loud a sound is over its whole length, in up to 4096 pieces. From -1 to 1.
struct Waveform {
  struct Piece {
    double low = 0;
    double high = 0;
    double loudness = 0;  // root mean square
  };

  static constexpr int kPieces = 4096;

  std::vector<Piece> pieces;
  double secondsPerPiece = 0;

  // Everything between two times taken together. Empty if nothing is known about it yet.
  std::optional<Piece> between(double from, double to) const;

  QByteArray save() const;
  static std::optional<Waveform> load(const QByteArray& data);
};

// Makes one out of samples as they come. If there are more than expected, two pieces become one.
class WaveformBuilder {
 public:
  WaveformBuilder(double samplesPerSecond, double expectedSeconds);

  void add(std::span<const float> samples);
  Waveform result() const;

 private:
  struct Sum {
    double low = 0;
    double high = 0;
    double squares = 0;
  };

  void halve();

  double samplesPerSecond_;
  qint64 samplesPerPiece_;
  std::vector<Sum> sums_;
  qint64 inLast_ = 0;
};

}  // namespace peek
