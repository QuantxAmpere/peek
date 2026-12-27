#include "blocks/TileCache.hpp"

#include <algorithm>

namespace peek {

TileCache::Tile* TileCache::find(const TileKey& key) {
  const auto tile = tiles_.find(key);
  return tile == tiles_.end() ? nullptr : &tile->second;
}

void TileCache::insert(const TileKey& key, QImage image, QRect pixels) {
  const qint64 bytes = image.sizeInBytes();
  if (const Tile* old = find(key)) bytes_ -= old->bytes;
  bytes_ += bytes;
  tiles_.insert_or_assign(
      key, Tile{.image = std::move(image), .pixels = pixels, .bytes = bytes, .lastSeen = now_});
}

void TileCache::see(const TileKey& key) {
  if (Tile* tile = find(key)) tile->lastSeen = now_;
}

void TileCache::trim() {
  while (bytes_ > limit_) {
    const auto oldest =
        std::ranges::min_element(tiles_, {}, [](const auto& entry) { return entry.second.lastSeen; });
    if (oldest == tiles_.end() || oldest->second.lastSeen >= now_) return;
    bytes_ -= oldest->second.bytes;
    tiles_.erase(oldest);
  }
}

void TileCache::dropOtherGenerations(int generation) {
  std::erase_if(tiles_, [&](const auto& entry) {
    if (entry.first.generation == generation) return false;
    bytes_ -= entry.second.bytes;
    return true;
  });
}

void TileCache::dropParts(const std::vector<bool>& isDropped) {
  std::erase_if(tiles_, [&](const auto& entry) {
    const auto part = static_cast<std::size_t>(entry.first.part);
    if (part < isDropped.size() && !isDropped[part]) return false;
    bytes_ -= entry.second.bytes;
    return true;
  });
}

void TileCache::clear() {
  tiles_.clear();
  bytes_ = 0;
}

}  // namespace peek
