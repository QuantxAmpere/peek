#include "session/ViewerRegistry.hpp"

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

}  // namespace peek
