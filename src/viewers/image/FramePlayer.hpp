#pragma once

#include <QImage>
#include <QObject>
#include <QTimer>
#include <deque>
#include <memory>
#include <vector>

#include "core/JobPool.hpp"

namespace peek {

// Plays an animated image in an endless loop. A few frames are decoded ahead, in jobs.
class FramePlayer : public QObject {
  Q_OBJECT

 public:
  FramePlayer(JobPool& jobs, QByteArray path, QObject* parent = nullptr);
  ~FramePlayer() override;
  Q_DISABLE_COPY_MOVE(FramePlayer)

  void start();
  void stop();

 Q_SIGNALS:
  void frameShown(const QImage& frame);

 private:
  struct Frame {
    QImage image;
    int milliseconds = 0;
  };

  class Decoder;

  void decode();
  void showNext();

  JobPool& jobs_;
  QByteArray path_;
  std::shared_ptr<Decoder> decoder_;  // used by one job at a time
  std::deque<Frame> frames_;
  QTimer timer_;
  bool isLate_ = false;  // the next frame should be on the screen already
  bool isDecoding_ = false;
  Job job_;
};

}  // namespace peek
