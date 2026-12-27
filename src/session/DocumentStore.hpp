#pragma once

#include <memory>
#include <vector>

#include "session/ViewerRegistry.hpp"

namespace peek {

// Owns the documents: the shown one, the preloaded one, and the last few that were shown.
class DocumentStore {
 public:
  struct Entry {
    const ViewerType* type = nullptr;
    std::unique_ptr<Document> document;
  };

  DocumentStore(const ViewerRegistry& registry, Context context) : registry_(registry), context_(context) {}

  // Loads ahead of time. Replaces the previous preload, unless it is the same file.
  void preload(const FileInfo& info);
  void cancelPreload();
  // The document for a file that is about to be shown, preloaded if possible. It becomes the shown one with
  // show(). Without a `type`, the one that fits best.
  const Entry& open(const FileInfo& info, const ViewerType* type = nullptr);
  // From now on `document` is the visible one; it has to come from open(). Lets go of old ones. Null for
  // none.
  void show(const Document* document);
  // Forgets everything, but the shown document.
  void clear();

  const ViewerRegistry& registry() const { return registry_; }

  const Context& context() const { return context_; }

  std::size_t size() const { return entries_.size(); }

 private:
  using Entries = std::vector<std::unique_ptr<Entry>>;

  Entry* find(const FileKey& key, const ViewerType& type);
  Entry& create(const FileInfo& info, const ViewerType& type, JobPriority priority);
  void prune();

  const ViewerRegistry& registry_;
  Context context_;
  Entries entries_;  // the last used one is at the end
  const Document* shown_ = nullptr;
  const Document* opening_ = nullptr;
  const Document* preloaded_ = nullptr;
};

}  // namespace peek
