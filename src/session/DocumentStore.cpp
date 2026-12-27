#include "session/DocumentStore.hpp"

#include <algorithm>
#include <ranges>

namespace peek {
namespace {

constexpr qint64 kMaxBytes = qint64{512} * 1024 * 1024;
constexpr std::size_t kMaxRemembered = 4;

}  // namespace

void DocumentStore::preload(const FileInfo& info) {
  const ViewerType& type = registry_.find(info);
  const Entry* known = find(info.key(), type);
  if (known == nullptr) known = &create(info, type, JobPriority::kPreload);
  preloaded_ = known->document.get();
  prune();
}

void DocumentStore::cancelPreload() {
  preloaded_ = nullptr;
  prune();
}

const DocumentStore::Entry& DocumentStore::open(const FileInfo& info, const ViewerType* type) {
  const ViewerType& viewer = type == nullptr ? registry_.find(info) : *type;
  Entry* entry = find(info.key(), viewer);
  if (entry == nullptr) entry = &create(info, viewer, JobPriority::kInteractive);
  opening_ = entry->document.get();
  // To the end: it is the last used one now.
  const auto position = std::ranges::find(entries_, entry, &std::unique_ptr<Entry>::get);
  std::rotate(position, position + 1, entries_.end());
  entry->document->activate();
  prune();
  return *entry;
}

void DocumentStore::show(const Document* document) {
  shown_ = document;
  opening_ = nullptr;
  prune();
}

void DocumentStore::clear() {
  preloaded_ = nullptr;
  opening_ = nullptr;
  std::erase_if(entries_, [this](const auto& entry) {
    return entry->document.get() != shown_ && !entry->document->isBusy();
  });
}

DocumentStore::Entry* DocumentStore::find(const FileKey& key, const ViewerType& type) {
  const auto entry = std::ranges::find_if(
      entries_, [&](const auto& each) { return each->type == &type && each->document->info().key() == key; });
  return entry == entries_.end() ? nullptr : entry->get();
}

DocumentStore::Entry& DocumentStore::create(const FileInfo& info, const ViewerType& type,
                                            JobPriority priority) {
  auto entry = std::make_unique<Entry>(Entry{.type = &type, .document = type.create(info, context_)});
  entry->document->load(priority);
  return *entries_.emplace_back(std::move(entry));
}

void DocumentStore::prune() {
  const auto isNeeded = [this](const Entry& entry) {
    const Document* document = entry.document.get();
    return document == shown_ || document == opening_ || document == preloaded_ || document->isBusy();
  };
  std::size_t count = 0;
  qint64 bytes = 0;
  Entries kept;
  for (auto& entry : std::views::reverse(entries_)) {
    bytes += entry->document->memoryCost();
    const bool isFinished = entry->document->stage() == Document::Stage::kReady;
    const bool isWorthIt = isFinished && ++count <= kMaxRemembered && bytes <= kMaxBytes;
    if (isNeeded(*entry) || isWorthIt) kept.push_back(std::move(entry));
  }
  std::ranges::reverse(kept);
  entries_ = std::move(kept);
}

}  // namespace peek
