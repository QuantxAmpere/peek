#include "viewers/image/FramePlayer.hpp"

#include <QFile>
#include <QImageReader>
#include <algorithm>
#include <optional>

#include "viewers/image/ImageFormat.hpp"

namespace peek {
namespace {

constexpr std::size_t kAhead = 6;
constexpr int kAtOnce = 3;
// Files with less than that mean "as fast as possible"; browsers take 100 ms then.
constexpr int kShortest = 20;
constexpr int kUsual = 100;

}  // namespace

class FramePlayer::Decoder {
 public:
  explicit Decoder(QString path) : path_(std::move(path)) {}

  std::vector<Frame> next(const std::stop_token& stop) {
    std::vector<Frame> frames;
    while (static_cast<int>(frames.size()) < kAtOnce && !stop.stop_requested()) {
      if (!reader_) reader_.emplace(path_);
      reader_->setAutoTransform(true);
      QImage image = reader_->read();
      if (image.isNull()) {
        // The end: from the start again, unless not even the first one can be read.
        reader_.reset();
        if (std::exchange(hasRead_, false)) continue;
        break;
      }
      hasRead_ = true;
      const int delay = reader_->nextImageDelay();
      frames.push_back(
          {.image = preparedImage(std::move(image)), .milliseconds = delay < kShortest ? kUsual : delay});
    }
    return frames;
  }

 private:
  QString path_;
  std::optional<QImageReader> reader_;
  bool hasRead_ = false;
};

FramePlayer::FramePlayer(JobPool& jobs, QByteArray path, QObject* parent)
    : QObject(parent), jobs_(jobs), path_(std::move(path)) {
  timer_.setSingleShot(true);
  timer_.setTimerType(Qt::PreciseTimer);
  connect(&timer_, &QTimer::timeout, this, &FramePlayer::showNext);
}

FramePlayer::~FramePlayer() = default;

void FramePlayer::start() {
  if (decoder_) return;
  decoder_ = std::make_shared<Decoder>(QFile::decodeName(path_));
  isLate_ = true;
  decode();
}

void FramePlayer::stop() {
  job_.cancel();
  isDecoding_ = false;
  timer_.stop();
  frames_.clear();
  decoder_.reset();
}

void FramePlayer::decode() {
  if (isDecoding_ || !decoder_ || frames_.size() >= kAhead) return;
  isDecoding_ = true;
  job_ = jobs_.run(
      JobPriority::kInteractive, this,
      [decoder = decoder_](const std::stop_token& stop) { return decoder->next(stop); },
      [this](std::vector<Frame> frames) {
        isDecoding_ = false;
        if (frames.empty()) return;
        std::ranges::move(frames, std::back_inserter(frames_));
        if (isLate_) showNext();
        decode();
      });
}

void FramePlayer::showNext() {
  isLate_ = frames_.empty();
  if (isLate_) return;
  const Frame frame = std::move(frames_.front());
  frames_.pop_front();
  timer_.start(frame.milliseconds);
  Q_EMIT frameShown(frame.image);
  decode();
}

}  // namespace peek
