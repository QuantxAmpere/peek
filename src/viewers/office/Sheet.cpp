#include "viewers/office/Sheet.hpp"

#include "viewers/office/SheetReader.hpp"
#include "viewers/office/ZipParts.hpp"

namespace peek {
namespace {

constexpr qint64 kBeginning = 1 << 20;  // bytes; enough for the first screen

}  // namespace

using Qt::StringLiterals::operator""_s;

std::span<const SheetCell> Sheet::row(qint64 index) const {
  if (index < 0 || index >= rowCount()) return {};
  const auto at = static_cast<std::size_t>(index);
  return std::span(cells).subspan(rows[at], rows[at + 1] - rows[at]);
}

qint64 Sheet::numberOf(qint64 row) const {
  const auto at = static_cast<std::size_t>(row);
  return at < numbers.size() ? numbers[at] : row + 1;
}

void Sheet::dropLastRow() {
  if (rowCount() == 0) return;
  rows.pop_back();
  cells.resize(rows.back());
  if (!numbers.empty()) numbers.pop_back();
}

QString Sheet::text(const SheetCell& cell) const {
  const auto index = static_cast<std::size_t>(std::max(0.0, cell.value));
  switch (cell.kind) {
    case SheetCell::Kind::kEmpty:
      return {};
    case SheetCell::Kind::kNumber:
      return book->formats[book->style(cell.style).format].number(cell.value, book->is1904);
    case SheetCell::Kind::kText:
      return index < book->strings.size()
                 ? book->formats[book->style(cell.style).format].text(book->strings[index])
                 : QString();
    case SheetCell::Kind::kOwnText:
    case SheetCell::Kind::kError:
      return index < texts.size() ? texts[index] : QString();
    case SheetCell::Kind::kBoolean:
      return cell.value != 0 ? u"TRUE"_s : u"FALSE"_s;
  }
  return {};
}

Result<std::shared_ptr<const Sheet>> Sheet::read(
    const std::shared_ptr<const Workbook>& book, int index, const std::stop_token& stop,
    const std::function<void(std::shared_ptr<const Sheet>)>& publish) {
  const QByteArray part = book->sheets.at(static_cast<std::size_t>(index)).part;
  const auto isWanted = [&part](const QByteArray& name) { return name == part; };
  // Unpacking all of a large sheet takes a while.
  const auto beginning = ZipParts::read(book->path, isWanted, stop, kBeginning);
  if (beginning && beginning->find(part).size() >= kBeginning) {
    SheetReader reader(beginning->find(part), book);
    reader.read(stop, {});
    auto sheet = std::make_shared<Sheet>(reader.take());
    sheet->dropLastRow();  // it ends somewhere in the middle
    if (sheet->rowCount() > 0) publish(std::move(sheet));
  }
  const auto parts = ZipParts::read(book->path, isWanted, stop);
  if (!parts) return std::unexpected(parts.error());
  const QByteArray data = parts->find(part);
  if (data.isEmpty())
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = u"A sheet is missing."_s});
  SheetReader reader(data, book);
  reader.read(stop, publish);
  return std::make_shared<const Sheet>(reader.take());
}

}  // namespace peek
