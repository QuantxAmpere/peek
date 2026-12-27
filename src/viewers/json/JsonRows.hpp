#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "viewers/json/JsonTree.hpp"

namespace peek {

struct JsonRow {
  yyjson_val* key;  // null in arrays and for the root
  yyjson_val* value;
  std::uint32_t index;  // in what it is in
  std::uint16_t depth;
  bool isOpen;
};

// The rows of a tree that can be seen: everything whose parents are open. Never changes; opening something
// makes a new list, in a job, because a list can have millions of rows.
class JsonRows {
 public:
  // Opened level by level, as long as there are not more rows than this.
  static std::shared_ptr<const JsonRows> open(std::shared_ptr<const JsonTree> tree, std::size_t about = 100);

  std::shared_ptr<const JsonRows> toggled(std::size_t at) const;
  // With everything below, up to this many rows.
  std::shared_ptr<const JsonRows> openedAll(std::size_t at, std::size_t most = 10'000) const;

  const std::vector<JsonRow>& all() const { return rows_; }

  const JsonTree& tree() const { return *tree_; }

 private:
  // The row behind everything that is in the one at `at`.
  std::size_t endOf(std::size_t at) const;

  std::shared_ptr<const JsonTree> tree_;
  std::vector<JsonRow> rows_;
};

}  // namespace peek
