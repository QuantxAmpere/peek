#include "viewers/archive/ArchiveTree.hpp"

#include <algorithm>

#include "core/NaturalOrder.hpp"

namespace peek {
namespace {

void addTo(qint64& sum, qint64 more) {
  if (more >= 0) sum = std::max<qint64>(sum, 0) + more;
}

// Between the parts of a path, because "/" is a folder as well: the one that a path from the root begins
// with.
constexpr char kBetween = '\0';

// "./a//b/" becomes "a" and "b". What leads out of the archive stays: that is something one wants to see.
QByteArray tidy(QByteArrayView path) {
  QByteArray result;
  result.reserve(path.size());
  if (path.startsWith('/')) result = "/";
  for (qsizetype at = 0; at < path.size();) {
    qsizetype end = path.indexOf('/', at);
    if (end < 0) end = path.size();
    const QByteArrayView part = path.sliced(at, end - at);
    at = end + 1;
    if (part.isEmpty() || part == ".") continue;
    if (!result.isEmpty()) result += kBetween;
    result += part;
  }
  return result;
}

}  // namespace

ArchiveTree::ArchiveTree() {
  nodes_.push_back({.entry = {.size = 0, .isFolder = true}});
}

QByteArrayView ArchiveTree::name(Id id) const {
  const Node& node = nodes_[id];
  return QByteArrayView(names_).sliced(static_cast<qsizetype>(node.name), node.length);
}

std::span<const ArchiveTree::Id> ArchiveTree::children(Id id) const {
  if (id + 1 >= firstChild_.size()) return {};
  return std::span(order_).subspan(firstChild_[id], firstChild_[id + 1] - firstChild_[id]);
}

ArchiveTree::Id ArchiveTree::append(Id parent, QByteArrayView name, const ArchiveEntry& entry) {
  const auto id = static_cast<Id>(nodes_.size());
  nodes_.push_back({.entry = entry,
                    .name = static_cast<std::uint64_t>(names_.size()),
                    .length = static_cast<std::uint32_t>(name.size()),
                    .parent = parent});
  names_.append(name);
  return id;
}

// From the root down, without calling itself: a path may have thousands of parts.
ArchiveTree::Id ArchiveTree::folder(QByteArrayView path) {
  if (path.isEmpty()) return kRoot;
  if (const auto known = folders_.constFind(path.toByteArray()); known != folders_.cend()) return *known;
  Id parent = kRoot;
  for (qsizetype at = 0; at < path.size();) {
    qsizetype end = path.indexOf(kBetween, at);
    if (end < 0) end = path.size();
    const QByteArray whole = path.first(end).toByteArray();
    const auto known = folders_.constFind(whole);
    if (known != folders_.cend()) {
      parent = *known;
    } else {
      parent = append(parent, path.sliced(at, end - at), {.isFolder = true});
      folders_.insert(whole, parent);
    }
    at = end + 1;
  }
  return parent;
}

void ArchiveTree::add(QByteArrayView path, const ArchiveEntry& entry) {
  const QByteArray clean = tidy(path);
  if (clean.isEmpty()) return;  // the folder that everything is in
  if (entry.packed >= 0) hasPacked_ = true;
  if (entry.isEncrypted) hasEncrypted_ = true;
  if (entry.isFolder) {
    nodes_[folder(clean)].entry.modified = entry.modified;
    return;
  }
  const qsizetype end = clean.lastIndexOf(kBetween);
  append(folder(QByteArrayView(clean).first(std::max<qsizetype>(end, 0))),
         QByteArrayView(clean).sliced(end + 1), entry);
  ++files_;
}

void ArchiveTree::finish() {
  for (Node& node : nodes_) {
    if (node.entry.isFolder) node.entry.size = node.entry.packed = -1;
  }
  nodes_.front().entry.size = 0;
  // Everything comes after the folder that it is in, so going backwards every folder is complete when it is
  // added.
  for (std::size_t i = nodes_.size(); i-- > 1;) {
    ArchiveEntry& folder = nodes_[nodes_[i].parent].entry;
    addTo(folder.size, nodes_[i].entry.size);
    addTo(folder.packed, nodes_[i].entry.packed);
  }

  firstChild_.assign(nodes_.size() + 1, 0);
  for (std::size_t i = 1; i < nodes_.size(); ++i)
    ++firstChild_[nodes_[i].parent + 1];
  for (std::size_t i = 1; i < firstChild_.size(); ++i)
    firstChild_[i] += firstChild_[i - 1];
  order_.resize(nodes_.size() - 1);
  std::vector<std::uint32_t> next(firstChild_.begin(), firstChild_.end() - 1);
  for (std::size_t i = 1; i < nodes_.size(); ++i)
    order_[next[nodes_[i].parent]++] = static_cast<Id>(i);
  for (std::size_t i = 0; i < nodes_.size(); ++i) {
    const auto begin = order_.begin() + firstChild_[i];
    const auto end = order_.begin() + firstChild_[i + 1];
    if (end - begin < 2) continue;
    std::sort(begin, end, [this](Id first, Id second) {
      const bool isFolder = nodes_[first].entry.isFolder;
      if (isFolder != nodes_[second].entry.isFolder) return isFolder;
      return comesBefore(name(first), name(second));
    });
  }
}

qint64 ArchiveTree::memoryCost() const {
  return static_cast<qint64>((nodes_.size() * sizeof(Node)) + (order_.size() * 8)) + names_.size();
}

}  // namespace peek
