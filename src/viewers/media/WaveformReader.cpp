#include "viewers/media/WaveformReader.hpp"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
}

#include <QElapsedTimer>
#include <memory>
#include <span>

#include "viewers/media/AvFile.hpp"

namespace peek {
namespace {

constexpr int kPublishEvery = 16;

struct Free {
  void operator()(AVCodecContext* codec) const { avcodec_free_context(&codec); }

  void operator()(AVPacket* packet) const { av_packet_free(&packet); }

  void operator()(AVFrame* frame) const { av_frame_free(&frame); }

  void operator()(SwrContext* converter) const { swr_free(&converter); }
};

template <typename T>
using Owned = std::unique_ptr<T, Free>;

std::unexpected<Error> broken(int code) {
  return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = avErrorText(code)});
}

// Turns whatever a decoder gives into one channel of floats.
class Mixer {
 public:
  std::span<const float> mix(const AVFrame& frame) {
    if (!converter_ || frame.format != format_ || frame.sample_rate != rate_ ||
        frame.ch_layout.nb_channels != channels_) {
      const AVChannelLayout mono = AV_CHANNEL_LAYOUT_MONO;
      SwrContext* converter = nullptr;
      swr_alloc_set_opts2(&converter, &mono, AV_SAMPLE_FMT_FLT, frame.sample_rate, &frame.ch_layout,
                          static_cast<AVSampleFormat>(frame.format), frame.sample_rate, 0, nullptr);
      converter_.reset(converter);
      // The average of all channels, so that the loudest possible sound is 1.
      if (converter_) av_opt_set_double(converter_.get(), "rematrix_maxval", 1, 0);
      if (!converter_ || swr_init(converter_.get()) < 0) {
        converter_.reset();
        return {};
      }
      format_ = frame.format;
      rate_ = frame.sample_rate;
      channels_ = frame.ch_layout.nb_channels;
    }
    samples_.resize(static_cast<std::size_t>(frame.nb_samples));
    auto* out = reinterpret_cast<std::uint8_t*>(samples_.data());
    const int count =
        swr_convert(converter_.get(), &out, frame.nb_samples, frame.extended_data, frame.nb_samples);
    return std::span(samples_).first(static_cast<std::size_t>(std::max(0, count)));
  }

 private:
  Owned<SwrContext> converter_;
  int format_ = -1;
  int rate_ = 0;
  int channels_ = 0;
  std::vector<float> samples_;
};

}  // namespace

Result<Waveform> readWaveform(const QByteArray& path, const std::stop_token& stop,
                              const std::function<void(Waveform)>& publish) {
  const auto file = AvFile::open(path, stop);
  if (!file) return std::unexpected(file.error());
  AVFormatContext* context = (*file)->context();
  const AVCodec* decoder = nullptr;
  const int index = av_find_best_stream(context, AVMEDIA_TYPE_AUDIO, -1, -1, &decoder, 0);
  if (index < 0)
    return std::unexpected(Error{.kind = Error::Kind::kUnsupported, .detail = avErrorText(index)});
  const std::span streams(context->streams, context->nb_streams);
  for (AVStream* stream : streams)
    if (stream->index != index) stream->discard = AVDISCARD_ALL;
  const Owned<AVCodecContext> codec(avcodec_alloc_context3(decoder));
  const AVCodecParameters* parameters = streams[static_cast<std::size_t>(index)]->codecpar;
  if (const int code = avcodec_parameters_to_context(codec.get(), parameters); code < 0) return broken(code);
  if (const int code = avcodec_open2(codec.get(), decoder, nullptr); code < 0) return broken(code);

  const double seconds = context->duration > 0 ? static_cast<double>(context->duration) / AV_TIME_BASE : 0;
  WaveformBuilder builder(std::max(1, parameters->sample_rate), seconds);
  const Owned<AVPacket> packet(av_packet_alloc());
  const Owned<AVFrame> frame(av_frame_alloc());
  Mixer mixer;
  QElapsedTimer sincePublished;
  sincePublished.start();
  bool isAtEnd = false;
  while (!isAtEnd) {
    if (stop.stop_requested()) return std::unexpected(Error{.kind = Error::Kind::kCancelled, .detail = {}});
    isAtEnd = av_read_frame(context, packet.get()) < 0;
    if (!isAtEnd && packet->stream_index != index) {
      av_packet_unref(packet.get());
      continue;
    }
    // A broken packet is a short silence, not the end.
    avcodec_send_packet(codec.get(), isAtEnd ? nullptr : packet.get());
    av_packet_unref(packet.get());
    while (avcodec_receive_frame(codec.get(), frame.get()) >= 0)
      builder.add(mixer.mix(*frame));
    if (sincePublished.elapsed() >= kPublishEvery) {
      sincePublished.restart();
      publish(builder.result());
    }
  }
  return builder.result();
}

}  // namespace peek
