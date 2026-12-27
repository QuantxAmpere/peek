#include "viewers/media/StillReader.hpp"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
}

#include <QTransform>
#include <cmath>
#include <span>

#include "viewers/media/MediaFacts.hpp"

namespace peek {
namespace {

constexpr int kMostPackets = 500;  // until the picture has to be there

}  // namespace

Result<std::unique_ptr<StillReader>> StillReader::open(const QByteArray& path, const QSize& most) {
  auto file = AvFile::open(path, {});
  if (!file) return std::unexpected(file.error());
  std::unique_ptr<StillReader> reader(new StillReader);
  reader->file_ = *std::move(file);
  AVFormatContext* context = reader->file_->context();
  const AVCodec* decoder = nullptr;
  reader->stream_ = av_find_best_stream(context, AVMEDIA_TYPE_VIDEO, -1, -1, &decoder, 0);
  if (reader->stream_ < 0)
    return std::unexpected(Error{.kind = Error::Kind::kUnsupported, .detail = avErrorText(reader->stream_)});
  const std::span streams(context->streams, context->nb_streams);
  for (AVStream* stream : streams)
    if (stream->index != reader->stream_) stream->discard = AVDISCARD_ALL;
  AVStream* stream = streams[static_cast<std::size_t>(reader->stream_)];
  stream->discard = AVDISCARD_NONKEY;

  reader->codec_ = avcodec_alloc_context3(decoder);
  avcodec_parameters_to_context(reader->codec_, stream->codecpar);
  // Threads for whole pictures would only add waiting, because there is just one.
  reader->codec_->thread_type = FF_THREAD_SLICE;
  reader->codec_->thread_count = 4;
  if (const int code = avcodec_open2(reader->codec_, decoder, nullptr); code < 0)
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = avErrorText(code)});
  reader->packet_ = av_packet_alloc();
  reader->frame_ = av_frame_alloc();
  reader->scaler_ = sws_alloc_context();
  reader->scaler_->flags = SWS_FAST_BILINEAR;
  reader->turned_ = turnOf(*stream);
  const QSize shown = shownSize(context, stream);
  QSize target = shown.scaled(most, Qt::KeepAspectRatio);
  if (target.width() > shown.width()) target = shown;
  reader->size_ = reader->turned_ % 180 == 0 ? target : target.transposed();
  return reader;
}

StillReader::~StillReader() {
  sws_free_context(&scaler_);
  av_frame_free(&frame_);
  av_packet_free(&packet_);
  avcodec_free_context(&codec_);
}

QImage StillReader::read(double seconds) {
  AVFormatContext* context = file_->context();
  const AVStream* stream =
      std::span(context->streams, context->nb_streams)[static_cast<std::size_t>(stream_)];
  qint64 time = std::llround(seconds / av_q2d(stream->time_base));
  if (stream->start_time != AV_NOPTS_VALUE) time += stream->start_time;
  if (av_seek_frame(context, stream_, time, AVSEEK_FLAG_BACKWARD) < 0) return {};
  avcodec_flush_buffers(codec_);
  for (int i = 0; i < kMostPackets && av_read_frame(context, packet_) >= 0; ++i) {
    if (packet_->stream_index != stream_ || (packet_->flags & AV_PKT_FLAG_KEY) == 0) {
      av_packet_unref(packet_);
      continue;
    }
    const qint64 found = packet_->pts != AV_NOPTS_VALUE ? packet_->pts : packet_->dts;
    if (found == lastTime_) {
      av_packet_unref(packet_);
      return {};
    }
    // The end of the stream makes the decoder hand out what it has, without waiting for more.
    avcodec_send_packet(codec_, packet_);
    av_packet_unref(packet_);
    avcodec_send_packet(codec_, nullptr);
    if (avcodec_receive_frame(codec_, frame_) >= 0) {
      lastTime_ = found;
      return convert(*frame_);
    }
    avcodec_flush_buffers(codec_);
  }
  return {};
}

QImage StillReader::convert(AVFrame& frame) {
  // Most files do not say it, and everybody guesses by the size. mpv does it like this.
  if (frame.colorspace == AVCOL_SPC_UNSPECIFIED)
    frame.colorspace = frame.width >= 1280 || frame.height > 576 ? AVCOL_SPC_BT709 : AVCOL_SPC_SMPTE170M;
  QImage image(size_, QImage::Format_RGBX8888);
  if (image.isNull()) return {};
  AVFrame* target = av_frame_alloc();
  target->format = AV_PIX_FMT_RGB0;
  target->width = image.width();
  target->height = image.height();
  target->data[0] = image.bits();
  target->linesize[0] = static_cast<int>(image.bytesPerLine());
  target->colorspace = AVCOL_SPC_RGB;
  target->color_range = AVCOL_RANGE_JPEG;
  const bool isBright = frame.color_trc == AVCOL_TRC_SMPTE2084 || frame.color_trc == AVCOL_TRC_ARIB_STD_B67;
  // Only HDR needs other colors; everything else is shown as it is.
  target->color_trc = isBright ? AVCOL_TRC_BT709 : frame.color_trc;
  target->color_primaries = isBright ? AVCOL_PRI_BT709 : frame.color_primaries;
  const int code = sws_scale_frame(scaler_, target, &frame);
  target->data[0] = nullptr;
  av_frame_free(&target);
  if (code < 0) return {};
  return turned_ == 0 ? image : image.transformed(QTransform().rotate(turned_));
}

}  // namespace peek
