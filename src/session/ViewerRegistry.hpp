#pragma once

#include <QByteArrayView>
#include <QUrl>
#include <cstdint>
#include <memory>
#include <vector>

#include "core/DiskCache.hpp"
#include "core/JobPool.hpp"
#include "core/JsonFile.hpp"
#include "core/Positions.hpp"
#include "core/Settings.hpp"
#include "session/Document.hpp"

namespace peek {

// What documents may use.
struct Context {
  JobPool& jobs;
  Positions& positions;
  Settings& settings;
  JsonFile& memory;  // what peek remembers without being asked, for all files together
  const DiskCache& cache;
};

enum class Preload : std::uint8_t {
  kAlways,
  kAfterPause,  // once the file has been selected for a moment
  kNever,
};

// Which keys a viewer gets besides those that work everywhere.
enum class KeyGroup : std::uint8_t { kDocument, kImage, kMedia, kModel, kGcode };

struct ViewerType {
  QByteArrayView name;
  QUrl qml;                       // the root item has a property `document`
  int (*match)(const FileInfo&);  // 0 = no, higher wins; content beats extension
  std::unique_ptr<Document> (*create)(const FileInfo&, const Context&);
  Preload preload = Preload::kAlways;
  KeyGroup keys = KeyGroup::kDocument;
  QByteArrayView warmUp = {};  // a small file in the resources to prepare it with, "." for a folder; else the
                               // program itself is used
};

// All viewers. One of them has to match every file.
class ViewerRegistry {
 public:
  explicit ViewerRegistry(std::vector<ViewerType> types) : types_(std::move(types)) {}

  const ViewerType& find(const FileInfo& info) const;

  // The viewer for everything else, which also explains errors.
  const ViewerType& fallback() const { return types_.back(); }

  const std::vector<ViewerType>& types() const { return types_; }

 private:
  std::vector<ViewerType> types_;
};

}  // namespace peek
