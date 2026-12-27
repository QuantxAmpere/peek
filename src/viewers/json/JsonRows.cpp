#include "viewers/json/JsonRows.hpp"

#include <yyjson.h>
#include <limits>

namespace peek {
namespace {

constexpr std::uint16_t kDeepest = std::numeric_limits<std::uint16_t>::max();

void appendChildren(const JsonRow& parent, std::vector<JsonRow>& rows) {
  const auto depth = static_cast<std::uint16_t>(parent.depth + 1);
  std::uint32_t index = 0;
  if (yyjson_is_obj(parent.value)) {
    yyjson_obj_iter each = yyjson_obj_iter_with(parent.value);
    while (yyjson_val* key = yyjson_obj_iter_next(&each)) {
      rows.push_back({.key = key,
                      .value = yyjson_obj_iter_get_val(key),
                      .index = index++,
                      .depth = depth,
                      .isOpen = false});
    }
  } else {
    yyjson_arr_iter each = yyjson_arr_iter_with(parent.value);
    while (yyjson_val* value = yyjson_arr_iter_next(&each))
      rows.push_back({.key = nullptr, .value = value, .index = index++, .depth = depth, .isOpen = false});
  }
}

bool canOpen(const JsonRow& row) {
  return !row.isOpen && yyjson_get_len(row.value) > 0 && yyjson_is_ctn(row.value) && row.depth < kDeepest;
}

// Opens what is closed, one level after the other, until there would be more than `most` rows.
std::vector<JsonRow> openLevels(std::vector<JsonRow> rows, std::size_t most) {
  for (bool isNew = true; isNew;) {
    isNew = false;
    std::vector<JsonRow> next;
    std::size_t total = rows.size();
    for (const JsonRow& row : rows) {
      next.push_back(row);
      if (!canOpen(row) || total + yyjson_get_len(row.value) > most) continue;
      next.back().isOpen = true;
      total += yyjson_get_len(row.value);
      appendChildren(row, next);
      isNew = true;
    }
    rows = std::move(next);
  }
  return rows;
}

}  // namespace

std::shared_ptr<const JsonRows> JsonRows::open(std::shared_ptr<const JsonTree> tree, std::size_t about) {
  auto rows = std::make_shared<JsonRows>();
  JsonRow root{.key = nullptr, .value = tree->root(), .index = 0, .depth = 0, .isOpen = false};
  rows->tree_ = std::move(tree);
  root.isOpen = canOpen(root);
  rows->rows_.push_back(root);
  // Always this far, even if that is a million rows.
  if (root.isOpen) appendChildren(root, rows->rows_);
  rows->rows_ = openLevels(std::move(rows->rows_), about);
  return rows;
}

std::size_t JsonRows::endOf(std::size_t at) const {
  std::size_t end = at + 1;
  while (end < rows_.size() && rows_[end].depth > rows_[at].depth)
    ++end;
  return end;
}

std::shared_ptr<const JsonRows> JsonRows::toggled(std::size_t at) const {
  auto result = std::make_shared<JsonRows>();
  result->tree_ = tree_;
  std::vector<JsonRow>& rows = result->rows_;
  const JsonRow& row = rows_[at];
  const bool opens = canOpen(row);
  rows.reserve(rows_.size() + (opens ? yyjson_get_len(row.value) : 0));
  rows.assign(rows_.begin(), rows_.begin() + static_cast<std::ptrdiff_t>(at) + 1);
  rows.back().isOpen = opens;
  if (opens) appendChildren(row, rows);
  rows.insert(rows.end(), rows_.begin() + static_cast<std::ptrdiff_t>(endOf(at)), rows_.end());
  return result;
}

std::shared_ptr<const JsonRows> JsonRows::openedAll(std::size_t at, std::size_t most) const {
  auto result = std::make_shared<JsonRows>();
  result->tree_ = tree_;
  JsonRow row = rows_[at];
  row.isOpen = false;
  const std::vector<JsonRow> below = openLevels({row}, most);
  std::vector<JsonRow>& rows = result->rows_;
  rows.assign(rows_.begin(), rows_.begin() + static_cast<std::ptrdiff_t>(at));
  rows.insert(rows.end(), below.begin(), below.end());
  rows.insert(rows.end(), rows_.begin() + static_cast<std::ptrdiff_t>(endOf(at)), rows_.end());
  return result;
}

}  // namespace peek
