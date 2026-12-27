#pragma once

#include <QImage>
#include <map>
#include <vector>

#include "blocks/TilePlan.hpp"

namespace peek {

// Finished tiles up to a limit of memory. The ones that nobody has looked at for the longest time go first.
class TileCache {
 public:
  struct Tile {
    QImage image;  // null once the graphics card has it
    QRect pixels;  // what the image covers, with its border
    qint64 bytes = 0;
    qint64 lastSeen = 0;
  };

  explicit TileCache(qint64 limit) : limit_(limit) {}

  bool contains(const TileKey& key) const { return tiles_.contains(key); }

  Tile* find(const TileKey& key);
  void insert(const TileKey& key, QImage image, QRect pixels);
  // Counts as seen now. Call startFrame() before the first one of a frame.
  void see(const TileKey& key);

  void startFrame() { ++now_; }

  // Drops what is over the limit, but nothing that was seen in this frame.
  void trim();
  void dropOtherGenerations(int generation);
  void dropParts(const std::vector<bool>& isDropped);  // by part

  void clear();

  qint64 bytes() const { return bytes_; }

  const std::map<TileKey, Tile>& tiles() const { return tiles_; }

 private:
  std::map<TileKey, Tile> tiles_;
  qint64 limit_;
  qint64 bytes_ = 0;
  qint64 now_ = 0;
};

}  // namespace peek
