#include "viewers/office/SheetReader.hpp"

#include <algorithm>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;

constexpr qint64 kFirstRows = 8000;  // that are shown while the rest is read; then eight times as many
constexpr int kMostColumns = 16384;
constexpr qint64 kMostRows = 1'048'576;
constexpr int kMostFrozen = 8;
constexpr int kMostFilled = 200;  // columns that count only because they have a color

}  // namespace

int SheetReader::columnOf(QStringView reference) {
  int column = 0;
  for (const QChar sign : reference) {
    if (sign < u'A' || sign > u'Z') break;
    column = (column * 26) + (sign.unicode() - u'A') + 1;
    if (column > kMostColumns) return -1;
  }
  return column - 1;
}

int SheetReader::rowOf(QStringView reference) {
  const auto* const digit =
      std::ranges::find_if(reference, [](QChar sign) { return sign >= u'0' && sign <= u'9'; });
  return reference.sliced(digit - reference.begin()).toInt();
}

void SheetReader::readColumn() {
  const QXmlStreamAttributes attributes = xml_.attributes();
  const int from = std::max(1, attributes.value("min"_L1).toInt());
  const int to = std::min(attributes.value("max"_L1).toInt(), kMostColumns);
  const bool isHidden = attributes.value("hidden"_L1) == "1"_L1 || attributes.value("hidden"_L1) == "true"_L1;
  const double width = isHidden ? 0 : std::max(1.0, attributes.value("width"_L1).toDouble());
  if (to < from) return;
  if (sheet_.widths.size() < static_cast<std::size_t>(to))
    sheet_.widths.resize(static_cast<std::size_t>(to), defaultWidth_);
  std::fill(sheet_.widths.begin() + from - 1, sheet_.widths.begin() + to, width);
}

void SheetReader::readPane() {
  const QXmlStreamAttributes attributes = xml_.attributes();
  if (attributes.value("state"_L1).startsWith("frozen"_L1))
    sheet_.frozen = std::clamp(attributes.value("ySplit"_L1).toInt(), 0, kMostFrozen);
}

// Rows that are not in the file are empty.
void SheetReader::fillRowsUpTo(qint64 number) {
  const auto end = static_cast<std::uint32_t>(sheet_.cells.size());
  for (; number_ < number; ++number_) {
    sheet_.rows.push_back(end);
    sheet_.numbers.push_back(static_cast<std::uint32_t>(number_ + 1));
  }
}

void SheetReader::readRow() {
  const QXmlStreamAttributes attributes = xml_.attributes();
  const qint64 given = attributes.value("r"_L1).toLongLong();
  const qint64 number = given > number_ ? given : number_ + 1;
  if (number > kMostRows) {
    xml_.skipCurrentElement();
    return;
  }
  const auto hidden = attributes.value("hidden"_L1);
  if (hidden == "1"_L1 || hidden == "true"_L1) {
    fillRowsUpTo(number - 1);
    number_ = number;
    hasHidden_ = true;
    xml_.skipCurrentElement();
    return;
  }
  fillRowsUpTo(number - 1);
  int column = 0;
  while (xml_.readNextStartElement()) {
    if (xml_.name() != "c"_L1) {
      xml_.skipCurrentElement();
      continue;
    }
    column = std::max(column, columnOf(xml_.attributes().value("r"_L1)));
    if (column < kMostColumns) {
      readCell(column);
    } else {
      xml_.skipCurrentElement();
    }
    ++column;
  }
  // Empty cells and rows at the end only have a style.
  sheet_.rows.push_back(static_cast<std::uint32_t>(sheet_.cells.size()));
  sheet_.numbers.push_back(static_cast<std::uint32_t>(number));
  number_ = number;
}

void SheetReader::readCell(int column) {
  using Kind = SheetCell::Kind;
  const QXmlStreamAttributes attributes = xml_.attributes();
  const auto type = attributes.value("t"_L1);
  SheetCell cell{.value = 0,
                 .column = static_cast<std::uint16_t>(column),
                 .style = static_cast<std::uint16_t>(attributes.value("s"_L1).toUInt()),
                 .kind = Kind::kEmpty};
  const auto own = [&](const QString& text, Kind kind) {
    cell.value = static_cast<double>(sheet_.texts.size());
    cell.kind = kind;
    sheet_.texts.push_back(text);
  };
  // The type is a view into the attributes, which are gone after the next element.
  const bool isShared = type == "s"_L1;
  const bool isBoolean = type == "b"_L1;
  const bool isError = type == "e"_L1;
  const bool isText = type == "str"_L1 || type == "d"_L1;
  QString inside;
  bool hasInside = false;
  while (xml_.readNextStartElement()) {
    if (xml_.name() == "v"_L1) {
      const QString text = xml_.readElementText();
      if (text.isEmpty()) continue;
      if (isError) {
        own(text, Kind::kError);
      } else if (isText) {
        own(text, Kind::kOwnText);
      } else {
        cell.value = text.toDouble();
        cell.kind = isShared ? Kind::kText : isBoolean ? Kind::kBoolean : Kind::kNumber;
      }
    } else if (xml_.name() == "is"_L1) {
      for (int depth = 1; depth > 0 && !xml_.atEnd();) {
        xml_.readNext();
        if (xml_.isEndElement()) --depth;
        if (xml_.isStartElement() && xml_.name() == "t"_L1)
          inside += xml_.readElementText();
        else if (xml_.isStartElement())
          ++depth;
      }
      hasInside = true;
    } else {
      xml_.skipCurrentElement();
    }
  }
  if (hasInside) own(inside, Kind::kOwnText);
  const bool isFilled = sheet_.book->style(cell.style).fill.isValid() && column < kMostFilled;
  if (cell.kind == Kind::kEmpty && !isFilled) return;
  sheet_.columns = std::max(sheet_.columns, column + 1);
  sheet_.cells.push_back(cell);
}

void SheetReader::readMerge() {
  const QString area = xml_.attributes().value("ref"_L1).toString();
  const qsizetype colon = area.indexOf(u':');
  if (colon < 0) return;
  const int from = columnOf(area);
  const int to = columnOf(QStringView(area).sliced(colon + 1));
  if (from >= 0 && to > from)
    sheet_.merged.insert(Sheet::key(rowOf(QStringView(area).first(colon)), from), to - from + 1);
}

void SheetReader::read(const std::stop_token& stop,
                       const std::function<void(std::shared_ptr<const Sheet>)>& publish) {
  qint64 next = kFirstRows;
  while (!xml_.atEnd() && !stop.stop_requested()) {
    if (xml_.readNext() != QXmlStreamReader::StartElement) continue;
    const auto name = xml_.name();
    if (name == "pane"_L1) readPane();
    if (name == "sheetFormatPr"_L1 && xml_.attributes().hasAttribute("defaultColWidth"_L1))
      defaultWidth_ = xml_.attributes().value("defaultColWidth"_L1).toDouble();
    if (name == "col"_L1) readColumn();
    if (name == "mergeCell"_L1) readMerge();
    if (name == "drawing"_L1 || name == "legacyDrawing"_L1)
      sheet_.hasPictures = name == "drawing"_L1 || sheet_.hasPictures;
    if (name != "row"_L1) continue;
    readRow();
    if (publish && sheet_.rowCount() >= next) {
      next *= 8;
      publish(std::make_shared<const Sheet>(sheet_));
    }
    if (sheet_.cells.size() >= Sheet::kMostCells) {
      sheet_.isCut = true;
      break;
    }
  }
  if (!hasHidden_) sheet_.numbers.clear();
  // Rows at the end without anything in them are of no use.
  while (sheet_.rows.size() > 1 && sheet_.rows[sheet_.rows.size() - 2] == sheet_.rows.back()) {
    sheet_.rows.pop_back();
    if (!sheet_.numbers.empty()) sheet_.numbers.pop_back();
  }
  sheet_.frozen = static_cast<int>(std::min<qint64>(sheet_.frozen, sheet_.rowCount()));
  sheet_.widths.resize(static_cast<std::size_t>(sheet_.columns), defaultWidth_);
}

}  // namespace peek
