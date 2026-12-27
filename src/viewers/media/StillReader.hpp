#pragma once

#include <QByteArray>
#include <QImage>
#include <QSize>
#include <memory>
#include <stop_token>

#include "core/Error.hpp"
#include "viewers/media/AvFile.hpp"

struct AVCodecContext;
struct AVFrame;
struct AVPacket;
struct SwsContext;

namespace peek {

// Reads single pictures out of a video, only those that can be decoded without any other. That takes a
// fraction of the time that a player needs for the same place. For one thread at a time.
class StillReader {
 public:
  // Pictures are made at most as large as `most`.
  static Result<std::unique_ptr<StillReader>> open(const QByteArray& path, const QSize& most);
  ~StillReader();
  Q_DISABLE_COPY_MOVE(StillReader)

  // The last picture before this time in seconds. Null if it is the same as last time, or if it is broken.
  QImage read(double seconds);

 private:
  StillReader() = default;

  QImage convert(AVFrame& frame);

  std::unique_ptr<AvFile> file_;
  AVCodecContext* codec_ = nullptr;
  AVPacket* packet_ = nullptr;
  AVFrame* frame_ = nullptr;
  SwsContext* scaler_ = nullptr;
  int stream_ = -1;
  qint64 lastTime_ = -1;
  QSize size_;      // as it is shown, before turning it
  int turned_ = 0;  // in degrees
};

}  // namespace peek
