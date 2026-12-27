#pragma once

#include <QByteArray>
#include <QImage>
#include <QSize>
#include <QString>
#include <stop_token>

#include "core/Error.hpp"

struct AVFormatContext;
struct AVStream;

namespace peek {

// What a video or audio file says about itself.
struct MediaFacts {
  double duration = 0;  // in seconds, 0 if unknown
  QSize picture;        // as it is shown; empty if there is none
  double picturesPerSecond = 0;
  QString videoCodec;
  QString audioCodec;  // empty without sound
  int sampleRate = 0;
  int channels = 0;
  QString title;
  QString artist;
  QString album;
  QImage cover;
};

Result<MediaFacts> readMediaFacts(const QByteArray& path, const std::stop_token& stop);

// How far the picture has to be turned to the right to stand upright: 0, 90, 180 or 270.
int turnOf(const AVStream& stream);
// Pixels need not be square, and phones store upright videos lying down.
QSize shownSize(AVFormatContext* context, AVStream* stream);

// "1:02:03", "4:05"
QString formatTime(double seconds);

}  // namespace peek
