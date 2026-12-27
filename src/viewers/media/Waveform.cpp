#include "viewers/media/Waveform.hpp"

#include <QDataStream>
#include <QIODevice>
#include <algorithm>
#include <cmath>

namespace peek {
namespace {

constexpr double kFull = 32767;

qint16 toShort(double value) {
  return static_cast<qint16>(std::lround(std::clamp(value, -1.0, 1.0) * kFull));
}

}  // namespace

std::optional<Waveform::Piece> Waveform::between(double from, double to) const {
  if (secondsPerPiece <= 0 || pieces.empty()) return std::nullopt;
  const auto first = static_cast<std::size_t>(std::max(0.0, from / secondsPerPiece));
  const auto last =
      std::max(first + 1, static_cast<std::size_t>(std::max(0.0, std::ceil(to / secondsPerPiece))));
  if (last > pieces.size() && first >= pieces.size()) return std::nullopt;
  Piece all;
  double squares = 0;
  const std::span range = std::span(pieces).subspan(first, std::min(last, pieces.size()) - first);
  for (const Piece& piece : range) {
    all.low = std::min(all.low, piece.low);
    all.high = std::max(all.high, piece.high);
    squares += piece.loudness * piece.loudness;
  }
  all.loudness = std::sqrt(squares / static_cast<double>(range.size()));
  return all;
}

QByteArray Waveform::save() const {
  QByteArray data;
  QDataStream stream(&data, QIODevice::WriteOnly);
  stream << secondsPerPiece << static_cast<qint32>(pieces.size());
  for (const Piece& piece : pieces)
    stream << toShort(piece.low) << toShort(piece.high) << toShort(piece.loudness);
  return data;
}

std::optional<Waveform> Waveform::load(const QByteArray& data) {
  QDataStream stream(data);
  Waveform waveform;
  qint32 count = 0;
  stream >> waveform.secondsPerPiece >> count;
  if (stream.status() != QDataStream::Ok || count < 0 || count > kPieces) return std::nullopt;
  waveform.pieces.resize(static_cast<std::size_t>(count));
  for (Piece& piece : waveform.pieces) {
    qint16 low = 0;
    qint16 high = 0;
    qint16 loudness = 0;
    stream >> low >> high >> loudness;
    piece = {.low = low / kFull, .high = high / kFull, .loudness = loudness / kFull};
  }
  if (stream.status() != QDataStream::Ok) return std::nullopt;
  return waveform;
}

WaveformBuilder::WaveformBuilder(double samplesPerSecond, double expectedSeconds)
    : samplesPerSecond_(samplesPerSecond),
      // Unknown: as if it was a minute. Pieces grow on their own.
      samplesPerPiece_(std::max(
          qint64{1},
          static_cast<qint64>(std::ceil(samplesPerSecond * (expectedSeconds > 0 ? expectedSeconds : 60) /
                                        Waveform::kPieces)))) {
  sums_.reserve(Waveform::kPieces + 1);
}

void WaveformBuilder::add(std::span<const float> samples) {
  while (!samples.empty()) {
    if (sums_.empty() || inLast_ == samplesPerPiece_) {
      if (sums_.size() == Waveform::kPieces) halve();
      sums_.emplace_back();
      inLast_ = 0;
    }
    const auto part =
        samples.first(std::min(samples.size(), static_cast<std::size_t>(samplesPerPiece_ - inLast_)));
    Sum& sum = sums_.back();
    float low = 0;
    float high = 0;
    float squares = 0;
    for (const float sample : part) {
      low = std::min(low, sample);
      high = std::max(high, sample);
      squares += sample * sample;
    }
    sum.low = std::min(sum.low, static_cast<double>(low));
    sum.high = std::max(sum.high, static_cast<double>(high));
    sum.squares += static_cast<double>(squares);
    inLast_ += static_cast<qint64>(part.size());
    samples = samples.subspan(part.size());
  }
}

void WaveformBuilder::halve() {
  for (std::size_t i = 0; i < sums_.size() / 2; ++i) {
    const Sum& left = sums_[2 * i];
    const Sum& right = sums_[(2 * i) + 1];
    sums_[i] = {.low = std::min(left.low, right.low),
                .high = std::max(left.high, right.high),
                .squares = left.squares + right.squares};
  }
  sums_.resize(sums_.size() / 2);
  samplesPerPiece_ *= 2;
}

Waveform WaveformBuilder::result() const {
  Waveform waveform;
  waveform.secondsPerPiece = static_cast<double>(samplesPerPiece_) / samplesPerSecond_;
  waveform.pieces.reserve(sums_.size());
  for (std::size_t i = 0; i < sums_.size(); ++i) {
    const auto count =
        static_cast<double>(i + 1 == sums_.size() ? std::max(inLast_, qint64{1}) : samplesPerPiece_);
    waveform.pieces.push_back(
        {.low = sums_[i].low, .high = sums_[i].high, .loudness = std::sqrt(sums_[i].squares / count)});
  }
  return waveform;
}

}  // namespace peek
