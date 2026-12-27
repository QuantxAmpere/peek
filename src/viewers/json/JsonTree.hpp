#pragma once

#include <QByteArray>
#include <QString>
#include <cstdint>
#include <expected>
#include <memory>

struct yyjson_doc;
struct yyjson_val;

namespace peek {

struct JsonError {
  QString message;
  qint64 position = 0;  // in bytes
};

// Everything that is in a JSON file, in its order. Never changes.
class JsonTree {
 public:
  // With `isLines` every line is a value of its own.
  static std::expected<std::shared_ptr<const JsonTree>, JsonError> parse(QByteArray text, bool isLines);
  ~JsonTree();
  Q_DISABLE_COPY_MOVE(JsonTree)

  yyjson_val* root() const;

  qint64 valueCount() const;

  qint64 memoryCost() const;

 private:
  JsonTree(QByteArray text, yyjson_doc* document) : text_(std::move(text)), document_(document) {}

  QByteArray text_;  // the strings of the document point into it
  yyjson_doc* document_;
};

}  // namespace peek
