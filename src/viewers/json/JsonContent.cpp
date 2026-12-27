#include "viewers/json/JsonContent.hpp"

#include <yyjson.h>
#include <QColor>
#include <QLocale>
#include <algorithm>
#include <cstring>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr int kIndent = 3;             // characters
constexpr std::size_t kLongest = 300;  // bytes of a string that are shown
constexpr qsizetype kSummary = 60;     // characters
constexpr std::size_t kMostInFull = std::size_t{200} * 1024;

QByteArrayView bytesOf(yyjson_val* value) {
  const char* text = yyjson_is_raw(value) ? yyjson_get_raw(value) : yyjson_get_str(value);
  return {text, static_cast<qsizetype>(yyjson_get_len(value))};
}

bool isLong(yyjson_val* value) {
  return yyjson_is_str(value) && yyjson_get_len(value) > kLongest;
}

// One line, whatever is in it.
QString quoted(QByteArrayView text) {
  const bool isCut = text.size() > static_cast<qsizetype>(kLongest);
  QString result = QString::fromUtf8(text.first(std::min(text.size(), static_cast<qsizetype>(kLongest))));
  if (isCut) {
    while (result.endsWith(QChar::ReplacementCharacter))
      result.chop(1);
  }
  for (qsizetype i = 0; i < result.size(); ++i) {
    const char16_t each = result[i].unicode();
    if (each == u'\n') {
      result.replace(i++, 1, "\\n"_L1);
    } else if (each == u'\t') {
      result.replace(i++, 1, "\\t"_L1);
    } else if (each < 0x20) {
      result[i] = QChar(0x2400 + each);
    }
  }
  return u'"' + result + (isCut ? u"…\""_s : u"\""_s);
}

// "{ name, version, … 14 }" or "[ 2048 ]"
QString summary(yyjson_val* value) {
  const std::size_t count = yyjson_get_len(value);
  if (yyjson_is_arr(value)) return count == 0 ? u"[ ]"_s : u"[ %1 ]"_s.arg(QLocale().toString(count));
  if (count == 0) return u"{ }"_s;
  QString text = u"{ "_s;
  yyjson_obj_iter each = yyjson_obj_iter_with(value);
  while (yyjson_val* key = yyjson_obj_iter_next(&each)) {
    if (text.size() > kSummary) return text + u"… "_s + QLocale().toString(count) + u" }"_s;
    const QByteArrayView name = bytesOf(key);
    text += QString::fromUtf8(name.first(std::min<qsizetype>(name.size(), kSummary))) + u", "_s;
  }
  return text.chopped(2) + u" }"_s;
}

struct Shown {
  QString text;
  Ink ink = Ink::kCodeText;
};

Shown show(const JsonRow& row) {
  yyjson_val* value = row.value;
  switch (yyjson_get_type(value)) {
    case YYJSON_TYPE_STR:
      return {.text = quoted(bytesOf(value)), .ink = codeInk(2)};
    case YYJSON_TYPE_RAW:
    case YYJSON_TYPE_NUM:
      return {.text = QString::fromUtf8(bytesOf(value)), .ink = codeInk(5)};
    case YYJSON_TYPE_BOOL:
      return {.text = yyjson_get_bool(value) ? u"true"_s : u"false"_s, .ink = codeInk(3)};
    case YYJSON_TYPE_NULL:
      return {.text = u"null"_s, .ink = codeInk(8)};
    default:
      if (row.isOpen)
        return {.text = (yyjson_is_obj(value) ? u"{ %1 }"_s : u"[ %1 ]"_s)
                            .arg(QLocale().toString(yyjson_get_len(value))),
                .ink = codeInk(8)};
      return {.text = summary(value), .ink = codeInk(8)};
  }
}

QString nameOf(const JsonRow& row) {
  if (row.key != nullptr) {
    const QByteArrayView name = bytesOf(row.key);
    return QString::fromUtf8(name.first(std::min(name.size(), static_cast<qsizetype>(kLongest))));
  }
  return row.depth == 0 ? QString() : QLocale().toString(row.index);
}

QColor colorOf(yyjson_val* value) {
  if (!yyjson_is_str(value)) return {};
  const QByteArrayView text = bytesOf(value);
  if (text.size() != 4 && text.size() != 7 && text.size() != 9) return {};
  if (text.front() != '#') return {};
  if (text.size() < 9) return QColor::fromString(QLatin1StringView(text));
  // Behind the color is how opaque it is; Qt expects that in front.
  const QByteArray turned = "#" + text.last(2).toByteArray() + text.sliced(1, 6).toByteArray();
  return QColor::fromString(QLatin1StringView(turned));
}

bool isLink(QByteArrayView text) {
  return text.size() < 2000 && (text.startsWith("https://") || text.startsWith("http://")) &&
         !text.contains(' ');
}

// Where the value begins, in characters.
qsizetype valueColumn(const JsonRow& row, const QString& name) {
  return (qsizetype{row.depth} * kIndent) + 2 + (name.isEmpty() ? 0 : name.size() + 2);
}

}  // namespace

void JsonContent::setRows(std::shared_ptr<const JsonRows> rows) {
  rows_ = std::move(rows);
  Q_EMIT reset();
  Q_EMIT countChanged();
}

const JsonRow* JsonContent::rowAt(double row) const {
  if (row < 0 || row >= static_cast<double>(count())) return nullptr;
  return &rows_->all()[static_cast<std::size_t>(row)];
}

void JsonContent::pieces(qint64 index, const RowMetrics& metrics, std::vector<RowPiece>& into) {
  const JsonRow* row = rowAt(static_cast<double>(index));
  if (row == nullptr) return;
  const auto add = [&](qsizetype column, QString text, TextStyle style) -> RowPiece& {
    into.push_back({.x = static_cast<double>(column) * metrics.character,
                    .width = 0,
                    .text = std::move(text),
                    .style = style,
                    .spans = {}});
    return into.back();
  };
  if (yyjson_is_ctn(row->value) && yyjson_get_len(row->value) > 0)
    add(qsizetype{row->depth} * kIndent, row->isOpen ? u"▾"_s : u"▸"_s, {.ink = codeInk(8)});
  const QString name = nameOf(*row);
  if (!name.isEmpty()) {
    add((qsizetype{row->depth} * kIndent) + 2, name + u':',
        {.ink = row->key != nullptr ? codeInk(6) : codeInk(8)});
  }
  Shown shown = show(*row);
  const bool underline = yyjson_is_str(row->value) && isLink(bytesOf(row->value));
  add(valueColumn(*row, name), std::move(shown.text), {.ink = shown.ink, .isUnderlined = underline}).swatch =
      colorOf(row->value);
}

bool JsonContent::toggle(double at, bool all) {
  const JsonRow* row = rowAt(at);
  if (row == nullptr || !yyjson_is_ctn(row->value) || yyjson_get_len(row->value) == 0) return false;
  toggling_ = jobs_.run(
      JobPriority::kInteractive, this,
      [rows = rows_, index = static_cast<std::size_t>(at), all](const std::stop_token&) {
        return all ? rows->openedAll(index) : rows->toggled(index);
      },
      [this](std::shared_ptr<const JsonRows> rows) { setRows(std::move(rows)); });
  return true;
}

QUrl JsonContent::linkAt(double at, double x, double character) const {
  const JsonRow* row = rowAt(at);
  if (row == nullptr || !yyjson_is_str(row->value) || character <= 0) return {};
  const QByteArrayView text = bytesOf(row->value);
  if (!isLink(text)) return {};
  const auto start = static_cast<double>(valueColumn(*row, nameOf(*row)));
  const double column = x / character;
  return column >= start && column < start + static_cast<double>(text.size()) + 2
             ? QUrl(QString::fromUtf8(text))
             : QUrl();
}

QString JsonContent::longTextAt(double at) const {
  const JsonRow* row = rowAt(at);
  if (row == nullptr || !isLong(row->value)) return {};
  const QByteArrayView text = bytesOf(row->value);
  return QString::fromUtf8(text.first(std::min(text.size(), static_cast<qsizetype>(kMostInFull))));
}

}  // namespace peek
