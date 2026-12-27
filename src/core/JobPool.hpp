#pragma once

#include <QObject>
#include <QPointer>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <stop_token>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace peek {

enum class JobPriority : std::uint8_t {
  kInteractive,  // someone is waiting for it
  kPreload,      // two threads of their own that stay out of everyone's way
};

class JobPool;

namespace detail {

struct JobState {
  std::stop_source stop;
  std::move_only_function<void()> task;  // guarded by the pool's mutex until a worker takes it
  JobPriority priority = JobPriority::kInteractive;
};

}  // namespace detail

// A handle to work in a JobPool. Destroying it cancels the work.
class Job {
 public:
  Job() = default;
  Job(Job&& other) noexcept = default;
  Job& operator=(Job&& other) noexcept;
  Job(const Job&) = delete;
  Job& operator=(const Job&) = delete;

  ~Job() { cancel(); }

  void cancel();
  // Only has an effect while the job still waits for a thread.
  void setPriority(JobPriority priority);

 private:
  friend class JobPool;

  Job(JobPool* pool, std::shared_ptr<detail::JobState> state) : pool_(pool), state_(std::move(state)) {}

  JobPool* pool_ = nullptr;
  std::shared_ptr<detail::JobState> state_;
};

// Hands partial results of running work to `done`. `work` asks due() to publish at most every 16 ms.
template <typename Value>
class Emitter {
 public:
  explicit Emitter(std::function<void(Value)> deliver) : deliver_(std::move(deliver)) {}

  bool due() const { return std::chrono::steady_clock::now() - last_ >= std::chrono::milliseconds(16); }

  void operator()(Value value) {
    last_ = std::chrono::steady_clock::now();
    deliver_(std::move(value));
  }

 private:
  std::function<void(Value)> deliver_;
  std::chrono::steady_clock::time_point last_;
};

// Runs work on worker threads and hands the results to the thread that the pool lives in, the GUI thread.
class JobPool : public QObject {
  Q_OBJECT

 public:
  explicit JobPool(QObject* parent = nullptr);
  ~JobPool() override;
  Q_DISABLE_COPY_MOVE(JobPool)

  // Runs `work(stop)` or `work(stop, emit)` on a worker thread and `done(result)` on the GUI thread, unless
  // `context` is gone or the job was cancelled by then. `work` must look at the token at least every 20 ms.
  template <typename Work, typename Done>
  [[nodiscard]] Job run(JobPriority priority, QObject* context, Work work, Done done) {
    auto state = std::make_shared<detail::JobState>();
    state->priority = priority;
    // Shared, because partial results need it as well as the final one. Only ever called on the GUI thread.
    auto sharedDone = std::make_shared<Done>(std::move(done));
    auto deliver = [this, stop = state->stop.get_token(), guard = QPointer<QObject>(context),
                    sharedDone]<typename Value>(Value&& value) {
      post([stop, guard, sharedDone, moved = std::forward<Value>(value)]() mutable {
        if (!stop.stop_requested() && guard) (*sharedDone)(std::move(moved));
      });
    };
    state->task = [work = std::move(work), stop = state->stop.get_token(),
                   deliver = std::move(deliver)]() mutable {
      if constexpr (std::is_invocable_v<Work&, std::stop_token>) {
        deliver(work(stop));
      } else {
        using Value = typename FirstArgument<Done>::Type;
        Emitter<Value> emitter{std::function<void(Value)>(deliver)};
        deliver(work(stop, emitter));
      }
    };
    enqueue(state);
    return {this, std::move(state)};
  }

  int interactiveThreads() const { return interactiveThreads_; }

 private:
  friend class Job;

  template <typename Function>
  struct FirstArgument : FirstArgument<decltype(&Function::operator())> {};

  template <typename Class, typename Return, typename Argument>
  struct FirstArgument<Return (Class::*)(Argument)> {
    using Type = std::remove_cvref_t<Argument>;
  };

  template <typename Class, typename Return, typename Argument>
  struct FirstArgument<Return (Class::*)(Argument) const> {
    using Type = std::remove_cvref_t<Argument>;
  };

  struct Queue {
    std::condition_variable_any ready;
    std::deque<std::shared_ptr<detail::JobState>> jobs;
  };

  Queue& queue(JobPriority priority) { return priority == JobPriority::kPreload ? preload_ : interactive_; }

  void enqueue(std::shared_ptr<detail::JobState> state);
  void remove(const std::shared_ptr<detail::JobState>& state);
  void reprioritize(const std::shared_ptr<detail::JobState>& state, JobPriority priority);
  void post(std::move_only_function<void()> function);
  void work(const std::stop_token& stop, JobPriority priority);

  int interactiveThreads_ = 0;
  std::mutex mutex_;
  Queue interactive_;
  Queue preload_;
  std::vector<std::jthread> threads_;  // last, so that they end before the queues do
};

}  // namespace peek
