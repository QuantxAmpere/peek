#include "viewers/media/AvFile.hpp"

extern "C" {
#include <libavformat/avformat.h>
}

#include <array>

namespace peek {

QString avErrorText(int code) {
  std::array<char, AV_ERROR_MAX_STRING_SIZE> text{};
  av_strerror(code, text.data(), text.size());
  return QString::fromUtf8(text.data());
}

Result<std::unique_ptr<AvFile>> AvFile::open(const QByteArray& path, std::stop_token stop) {
  std::unique_ptr<AvFile> file(new AvFile(std::move(stop)));
  file->context_ = avformat_alloc_context();
  if (file->context_ == nullptr) return std::unexpected(Error{.kind = Error::Kind::kInternal, .detail = {}});
  file->context_->interrupt_callback = {
      .callback =
          [](void* data) { return static_cast<const std::stop_token*>(data)->stop_requested() ? 1 : 0; },
      .opaque = &file->stop_};
  // A file may refer to others. Nothing but files is read for that, above all nothing from the network.
  AVDictionary* options = nullptr;
  av_dict_set(&options, "protocol_whitelist", "file", 0);
  int code = avformat_open_input(&file->context_, QByteArray("file:" + path).constData(), nullptr, &options);
  av_dict_free(&options);
  if (code >= 0) code = avformat_find_stream_info(file->context_, nullptr);
  if (code >= 0) return file;
  if (file->stop_.stop_requested())
    return std::unexpected(Error{.kind = Error::Kind::kCancelled, .detail = {}});
  if (code == AVERROR(EACCES))
    return std::unexpected(Error{.kind = Error::Kind::kNoPermission, .detail = {}});
  if (code == AVERROR(ENOENT)) return std::unexpected(Error{.kind = Error::Kind::kNotFound, .detail = {}});
  return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = avErrorText(code)});
}

AvFile::~AvFile() {
  avformat_close_input(&context_);
}

}  // namespace peek
