#include "session/ViewerRegistry.hpp"

#include <algorithm>

namespace peek {

const ViewerType& ViewerRegistry::find(const FileInfo& info) const {
  const ViewerType* best = &fallback();
  int bestMatch = 0;
  for (const ViewerType& type : types_) {
    const int match = type.match(info);
    if (match <= bestMatch) continue;
    best = &type;
    bestMatch = match;
  }
  return *best;
}

const ViewerType* ViewerRegistry::otherSide(const FileInfo& info, const ViewerType& shown,
                                            bool hasFailed) const {
  if (shown.side == Side::kNone || !info.isRegular() || info.head.isEmpty()) return nullptr;
  const ViewerType& usual = find(info);
  if (!hasFailed && usual.side != Side::kNone && usual.side != shown.side) return &usual;
  return named(shown.side == Side::kText ? "binary" : "code");
}

const ViewerType* ViewerRegistry::named(QByteArrayView name) const {
  const auto type = std::ranges::find(types_, name, &ViewerType::name);
  return type == types_.end() ? nullptr : &*type;
}

}  // namespace peek
