#include "viewers/json/JsonTree.hpp"

#include <yyjson.h>
#include <algorithm>
#include <span>

namespace peek {
namespace {

// Makes one array of the lines. Every place stays where it was, but for the bracket in front.
void joinLines(QByteArray& text) {
  while (!text.isEmpty() && static_cast<unsigned char>(text.back()) <= ' ')
    text.chop(1);
  text.prepend('[');
  text.append(']');
  bool isEmpty = true;  // the line so far
  for (char& each : std::span(text.data() + 1, static_cast<std::size_t>(text.size()) - 1)) {
    if (each == '\n') {
      if (!isEmpty) each = ',';
      isEmpty = true;
    } else if (static_cast<unsigned char>(each) > ' ') {
      isEmpty = false;
    }
  }
}

}  // namespace

std::expected<std::shared_ptr<const JsonTree>, JsonError> JsonTree::parse(QByteArray text, bool isLines) {
  if (isLines) joinLines(text);
  const qsizetype size = text.size();
  text.append(YYJSON_PADDING_SIZE, '\0');
  // Numbers stay as they are written: 1.10 is not 1.1, and large ones would lose their last digits.
  constexpr yyjson_read_flag kFlags =
      YYJSON_READ_INSITU | YYJSON_READ_JSON5 | YYJSON_READ_NUMBER_AS_RAW | YYJSON_READ_ALLOW_INVALID_UNICODE;
  yyjson_read_err error{};
  yyjson_doc* document =
      yyjson_read_opts(text.data(), static_cast<std::size_t>(size), kFlags, nullptr, &error);
  if (document == nullptr) {
    const auto position = static_cast<qint64>(error.pos) - (isLines ? 1 : 0);
    return std::unexpected(
        JsonError{.message = QString::fromUtf8(error.msg), .position = std::max<qint64>(0, position)});
  }
  return std::shared_ptr<const JsonTree>(new JsonTree(std::move(text), document));
}

JsonTree::~JsonTree() {
  yyjson_doc_free(document_);
}

yyjson_val* JsonTree::root() const {
  return yyjson_doc_get_root(document_);
}

qint64 JsonTree::valueCount() const {
  return static_cast<qint64>(yyjson_doc_get_val_count(document_));
}

qint64 JsonTree::memoryCost() const {
  return text_.size() + (valueCount() * 16);
}

}  // namespace peek
