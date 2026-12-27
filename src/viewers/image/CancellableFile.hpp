#pragma once

#include <QFile>
#include <stop_token>

namespace peek {

// A file that ends early when a job is cancelled. Decoders cannot be stopped in any other way.
class CancellableFile : public QFile {
 public:
  CancellableFile(const QString& path, std::stop_token stop) : QFile(path), stop_(std::move(stop)) {}

 protected:
  qint64 readData(char* data, qint64 size) override {
    return stop_.stop_requested() ? -1 : QFile::readData(data, size);
  }

 private:
  std::stop_token stop_;
};

}  // namespace peek
