#pragma once

#include <QByteArray>
#include <QFont>
#include <QString>
#include <cstdint>
#include <stop_token>
#include <vector>

#include "text/TextFile.hpp"

namespace peek {

// The rows of a CSV file. Never changes. Remembers only where every 256th row begins and takes the others
// apart when they are asked for.
class CsvFile {
 public:
  using Row = std::vector<QString>;

  struct Format {
    char separator = ',';
    bool hasHeader = false;
  };

  // Nothing if it was stopped.
  static std::shared_ptr<const CsvFile> index(RawText text, const Format& format,
                                              const std::stop_token& stop);

  static Format guess(QByteArrayView text);
  // Digits, with signs, separators, percent or an exponent.
  static bool isNumber(QStringView text);

  const Format& format() const { return format_; }

  const RawText& text() const { return text_; }

  qint64 rowCount() const { return count_ - (format_.hasHeader ? 1 : 0); }  // without the header

  Row row(qint64 index) const { return parse(index + (format_.hasHeader ? 1 : 0)); }

  Row header() const { return format_.hasHeader ? parse(0) : Row(); }

 private:
  static constexpr qint64 kStep = 256;

  Row parse(qint64 index) const;

  RawText text_;
  Format format_;
  std::vector<std::uint32_t> starts_;  // of every 256th row
  qint64 count_ = 0;
};

}  // namespace peek
