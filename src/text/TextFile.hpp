#pragma once

#include <QByteArray>
#include <QByteArrayView>
#include <QString>
#include <cstdint>
#include <functional>
#include <memory>
#include <stop_token>
#include <vector>

#include "core/Error.hpp"

namespace peek {

// The text of a file, as UTF-8, and where its lines begin. Of a file that is no text, the bytes as they are,
// which showBytes() makes readable. Never changes, so that jobs can use it. It is read into memory and not
// mapped: a log that gets shorter while it is shown would crash the whole program.
class TextFile {
 public:
  static constexpr qint64 kMost = qint64{256} * 1024 * 1024;

  enum class Content : std::uint8_t { kText, kBytes };

  explicit TextFile(QByteArray utf8, QString encoding = {}, bool isCut = false,
                    Content content = Content::kText);

  const QByteArray& data() const { return data_; }

  qint64 lineCount() const { return static_cast<qint64>(starts_.size()); }

  bool isBinary() const { return content_ == Content::kBytes; }

  // Without the line break.
  QByteArrayView line(qint64 index) const;

  qint64 lineStart(qint64 index) const { return starts_[static_cast<std::size_t>(index)]; }

  qint64 lineAt(qint64 position) const;

  qint64 longestLine() const { return longest_; }  // in bytes

  const QString& encoding() const { return encoding_; }  // empty for UTF-8

  bool isCut() const { return isCut_; }  // whether the file goes on

 private:
  QByteArray data_;
  std::vector<std::uint32_t> starts_;
  qint64 longest_ = 0;
  QString encoding_;
  bool isCut_;
  Content content_;
};

struct TextRequest {
  QByteArray path;
  qint64 most = TextFile::kMost;  // bytes to read
  bool takesBytes = false;        // also what is no text, instead of an error
};

// The bytes of a text file, turned into UTF-8.
struct RawText {
  QByteArray utf8;
  QString encoding;
  bool isCut = false;     // whether the file goes on, after a whole line
  bool isBinary = false;  // then it is not UTF-8, but what is in the file
};

// Reads a file. Publishes its beginning as soon as that is there, if it is a long one.
Result<RawText> readText(const TextRequest& request, const std::stop_token& stop,
                         const std::function<void(RawText)>& publish);
Result<std::shared_ptr<const TextFile>> loadText(
    const TextRequest& request, const std::stop_token& stop,
    const std::function<void(std::shared_ptr<const TextFile>)>& publish);

// Turns the bytes of a file into UTF-8: that is what they are if they are valid, UTF-16 with a byte order
// mark, else Windows-1252. Sets `encoding` to the name of what it was, if it was something else.
QByteArray toUtf8(QByteArray bytes, QString& encoding);

}  // namespace peek
