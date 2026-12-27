#pragma once

#include <optional>
#include <utility>

namespace peek {

// Someone asks for more than can be done, but only the newest wish matters. One thing is done at a time;
// whatever comes meanwhile replaces what was still waiting.
template <typename Wish>
class Latest {
 public:
  // What has to be started now, if anything.
  std::optional<Wish> ask(Wish wish) {
    if (std::exchange(isBusy_, true)) {
      waiting_ = std::move(wish);
      return std::nullopt;
    }
    return wish;
  }

  // The last one is finished. The next one, if there is any.
  std::optional<Wish> finish() {
    auto next = std::exchange(waiting_, std::nullopt);
    isBusy_ = next.has_value();
    return next;
  }

  bool isBusy() const { return isBusy_; }

  void reset() { *this = {}; }

 private:
  std::optional<Wish> waiting_;
  bool isBusy_ = false;
};

}  // namespace peek
