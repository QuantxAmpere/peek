#include "viewers/archive/ArchiveRows.hpp"

#include <QString>
#include <ranges>

#include "core/Format.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

QString sizeOf(qint64 bytes) {
  return bytes < 0 ? QString() : formatSize(static_cast<std::uint64_t>(bytes));
}

// Line breaks and the like can be seen instead of doing something.
QString visible(QByteArrayView name) {
  constexpr char16_t kPictures = 0x2400;
  QString text = QString::fromUtf8(name);
  for (QChar& each : text) {
    if (each.unicode() < 0x20) each = QChar(kPictures + each.unicode());
  }
  return text;
}

}  // namespace

ArchiveRows::Laid ArchiveRows::lay(std::shared_ptr<const ArchiveTree> tree, std::unordered_set<Id> open) {
  Laid laid{.tree = std::move(tree), .open = std::move(open), .rows = {}};
  std::vector<Row> waiting;
  const auto push = [&](Id folder, int depth) {
    for (const Id child : std::views::reverse(laid.tree->children(folder)))
      waiting.push_back({.id = child, .depth = depth});
  };
  push(ArchiveTree::kRoot, 0);
  while (!waiting.empty()) {
    const Row row = waiting.back();
    waiting.pop_back();
    laid.rows.push_back(row);
    if (laid.open.contains(row.id)) push(row.id, row.depth + 1);
  }
  return laid;
}

void ArchiveRows::take(Laid laid) {
  tree_ = std::move(laid.tree);
  open_ = std::move(laid.open);
  rows_ = std::move(laid.rows);
  Q_EMIT reset();
  Q_EMIT countChanged();
}

void ArchiveRows::setTree(std::shared_ptr<const ArchiveTree> tree) {
  // If everything is in one folder, that one is open. Also if there is only one in that.
  std::unordered_set<Id> open = isTouched_ ? open_ : std::unordered_set<Id>();
  for (Id folder = ArchiveTree::kRoot; !isTouched_;) {
    const auto children = tree->children(folder);
    if (children.size() != 1 || !tree->node(children.front()).entry.isFolder) break;
    folder = children.front();
    open.insert(folder);
  }
  laying_ = jobs_.run(
      JobPriority::kInteractive, this,
      [tree = std::move(tree), open = std::move(open)](const std::stop_token&) mutable {
        return lay(std::move(tree), std::move(open));
      },
      [this](Laid laid) { take(std::move(laid)); });
}

bool ArchiveRows::toggle(double at, bool all) {
  if (at < 0 || at >= static_cast<double>(count())) return false;
  const Id id = rows_[static_cast<std::size_t>(at)].id;
  if (tree_->children(id).empty()) return false;
  isTouched_ = true;
  laying_ = jobs_.run(
      JobPriority::kInteractive, this,
      [tree = tree_, open = open_, id, all](const std::stop_token&) mutable {
        if (!all) {
          if (open.erase(id) == 0) open.insert(id);
          return lay(std::move(tree), std::move(open));
        }
        std::vector<Id> waiting = {id};
        while (!waiting.empty()) {
          const Id folder = waiting.back();
          waiting.pop_back();
          open.insert(folder);
          for (const Id child : tree->children(folder)) {
            if (tree->node(child).entry.isFolder) waiting.push_back(child);
          }
        }
        return lay(std::move(tree), std::move(open));
      },
      [this](Laid laid) { take(std::move(laid)); });
  return true;
}

std::vector<EntryRows::Column> ArchiveRows::columns() const {
  std::vector<Column> all = {{.title = u"Size"_s, .width = 90}};
  if (tree_ && tree_->hasPackedSizes()) all.push_back({.title = u"Packed"_s, .width = 90});
  all.push_back({.title = u"Changed"_s, .width = 160});
  return all;
}

EntryRows::Entry ArchiveRows::entry(qint64 row) const {
  const Row& shown = rows_[static_cast<std::size_t>(row)];
  const ArchiveEntry& entry = tree_->node(shown.id).entry;
  Entry result{.name = visible(tree_->name(shown.id)),
               .note = entry.isLink ? u"link"_s : QString(),
               .cells = {sizeOf(entry.size)},
               .depth = shown.depth,
               .isFolder = entry.isFolder,
               .hasContent = !tree_->children(shown.id).empty(),
               .isOpen = open_.contains(shown.id),
               .isLocked = entry.isEncrypted};
  if (tree_->hasPackedSizes()) result.cells << sizeOf(entry.packed);
  result.cells << (entry.modified < 0 ? QString() : formatTime(entry.modified));
  return result;
}

}  // namespace peek
