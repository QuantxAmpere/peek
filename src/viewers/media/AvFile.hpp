#pragma once

#include <QByteArray>
#include <memory>
#include <stop_token>

#include "core/Error.hpp"

struct AVFormatContext;

namespace peek {

// A file that FFmpeg has opened, for one job. Reading ends when the job is cancelled.
class AvFile {
 public:
  static Result<std::unique_ptr<AvFile>> open(const QByteArray& path, std::stop_token stop);
  ~AvFile();
  Q_DISABLE_COPY_MOVE(AvFile)

  AVFormatContext* context() const { return context_; }

 private:
  explicit AvFile(std::stop_token stop) : stop_(std::move(stop)) {}

  std::stop_token stop_;
  AVFormatContext* context_ = nullptr;
};

QString avErrorText(int code);

}  // namespace peek
