#include "viewers/media/MediaFacts.hpp"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/display.h>
}

#include <algorithm>
#include <cmath>
#include <map>
#include <span>

#include "viewers/media/AvFile.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr int kCoverSize = 640;

QString codecName(AVCodecID id) {
  static const std::map<AVCodecID, QString> kNames = {
      {AV_CODEC_ID_H264, u"H.264"_s},        {AV_CODEC_ID_HEVC, u"H.265"_s},
      {AV_CODEC_ID_VVC, u"H.266"_s},         {AV_CODEC_ID_MPEG4, u"MPEG-4"_s},
      {AV_CODEC_ID_MPEG2VIDEO, u"MPEG-2"_s}, {AV_CODEC_ID_PRORES, u"ProRes"_s},
      {AV_CODEC_ID_THEORA, u"Theora"_s},     {AV_CODEC_ID_VORBIS, u"Vorbis"_s},
      {AV_CODEC_ID_OPUS, u"Opus"_s},         {AV_CODEC_ID_MJPEG, u"Motion JPEG"_s}};
  const auto name = kNames.find(id);
  if (name != kNames.end()) return name->second;
  const QString code = QString::fromLatin1(avcodec_get_name(id));
  return code.startsWith("pcm_"_L1) ? u"PCM"_s : code.toUpper();
}

QString tag(const AVDictionary* tags, const char* name) {
  const AVDictionaryEntry* entry = av_dict_get(tags, name, nullptr, 0);
  return entry == nullptr ? QString() : QString::fromUtf8(entry->value).simplified();
}

QImage coverOf(const AVStream& stream) {
  const AVPacket& packet = stream.attached_pic;
  QImage cover = QImage::fromData(packet.data, packet.size);
  if (std::max(cover.width(), cover.height()) > kCoverSize)
    cover = cover.scaled(kCoverSize, kCoverSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
  return cover;
}

}  // namespace

int turnOf(const AVStream& stream) {
  const AVCodecParameters& codec = *stream.codecpar;
  const AVPacketSideData* turned =
      av_packet_side_data_get(codec.coded_side_data, codec.nb_coded_side_data, AV_PKT_DATA_DISPLAYMATRIX);
  if (turned == nullptr) return 0;
  // To the left, from -180 to 180.
  const double angle = av_display_rotation_get(reinterpret_cast<const std::int32_t*>(turned->data));
  return std::isnan(angle) ? 0 : static_cast<int>((std::lround(-angle / 90) % 4 + 4) % 4) * 90;
}

QSize shownSize(AVFormatContext* context, AVStream* stream) {
  QSizeF size(stream->codecpar->width, stream->codecpar->height);
  const AVRational aspect = av_guess_sample_aspect_ratio(context, stream, nullptr);
  if (aspect.num > 0 && aspect.den > 0) size.rwidth() *= av_q2d(aspect);
  if (turnOf(*stream) % 180 != 0) size.transpose();
  return size.toSize();
}

Result<MediaFacts> readMediaFacts(const QByteArray& path, const std::stop_token& stop) {
  const auto file = AvFile::open(path, stop);
  if (!file) return std::unexpected(file.error());
  AVFormatContext* context = (*file)->context();
  MediaFacts facts;
  if (context->duration > 0) facts.duration = static_cast<double>(context->duration) / AV_TIME_BASE;
  const AVDictionary* tags = context->metadata;
  for (AVStream* stream : std::span(context->streams, context->nb_streams)) {
    const AVCodecParameters& codec = *stream->codecpar;
    if ((stream->disposition & AV_DISPOSITION_ATTACHED_PIC) != 0) {
      if (facts.cover.isNull()) facts.cover = coverOf(*stream);
    } else if (codec.codec_type == AVMEDIA_TYPE_VIDEO && facts.picture.isEmpty()) {
      facts.picture = shownSize(context, stream);
      facts.picturesPerSecond = av_q2d(av_guess_frame_rate(context, stream, nullptr));
      facts.videoCodec = codecName(codec.codec_id);
    } else if (codec.codec_type == AVMEDIA_TYPE_AUDIO && facts.audioCodec.isEmpty()) {
      facts.audioCodec = codecName(codec.codec_id);
      facts.sampleRate = codec.sample_rate;
      facts.channels = codec.ch_layout.nb_channels;
      // Ogg keeps the tags with the stream.
      if (av_dict_count(tags) == 0) tags = stream->metadata;
    }
  }
  if (facts.picture.isEmpty() && facts.audioCodec.isEmpty())
    return std::unexpected(
        Error{.kind = Error::Kind::kUnsupported, .detail = u"There is neither a picture nor sound in it."_s});
  facts.title = tag(tags, "title");
  facts.artist = tag(tags, "artist");
  facts.album = tag(tags, "album");
  return facts;
}

QString formatTime(double seconds) {
  const auto whole = static_cast<qint64>(std::max(0.0, std::isfinite(seconds) ? seconds : 0.0));
  const auto two = [](qint64 number) { return QString::number(number).rightJustified(2, u'0'); };
  if (whole < 3600) return QString::number(whole / 60) + u':' + two(whole % 60);
  return QString::number(whole / 3600) + u':' + two(whole / 60 % 60) + u':' + two(whole % 60);
}

}  // namespace peek
