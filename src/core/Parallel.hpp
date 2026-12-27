#pragma once

#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>

namespace peek {

// Calls work(0) to work(count - 1) on up to `threads` threads, this one included, and waits for all of them.
// For large work inside of a job.
template <typename Work>
void inParallel(int count, int threads, const Work& work) {
  std::atomic<int> next = 0;
  const auto run = [&] {
    for (int index = next++; index < count; index = next++)
      work(index);
  };
  const int others = std::min(count, threads) - 1;
  std::vector<std::jthread> helpers;
  helpers.reserve(static_cast<std::size_t>(std::max(0, others)));
  for (int i = 0; i < others; ++i)
    helpers.emplace_back(run);
  run();
}

}  // namespace peek
