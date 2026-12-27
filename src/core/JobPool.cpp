#include "core/JobPool.hpp"

#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <QMetaObject>
#include <algorithm>

namespace peek {
namespace {

constexpr int kPreloadThreads = 2;

// Lets everything else on the computer go first. Only for the calling thread; there is no way back up without
// privileges.
void becomeBackgroundThread() {
  constexpr int kIoprioWhoProcess = 1;
  constexpr int kIoprioIdle = 3 << 13;
  const auto thread = static_cast<id_t>(gettid());
  setpriority(PRIO_PROCESS, thread, 10);
  syscall(SYS_ioprio_set, kIoprioWhoProcess, thread, kIoprioIdle);
}

}  // namespace

Job& Job::operator=(Job&& other) noexcept {
  if (this == &other) return *this;
  cancel();
  pool_ = other.pool_;
  state_ = std::move(other.state_);
  return *this;
}

void Job::cancel() {
  if (!state_) return;
  // The stop comes first: whoever holds the state from now on sees it.
  if (state_->stop.request_stop()) pool_->remove(state_);
  state_.reset();
}

void Job::setPriority(JobPriority priority) {
  if (state_) pool_->reprioritize(state_, priority);
}

JobPool::JobPool(QObject* parent)
    : QObject(parent),
      interactiveThreads_(std::max(4, static_cast<int>(std::jthread::hardware_concurrency()) / 2)) {
  for (int i = 0; i < interactiveThreads_; ++i) {
    threads_.emplace_back([this](const std::stop_token& stop) { work(stop, JobPriority::kInteractive); });
  }
  for (int i = 0; i < kPreloadThreads; ++i) {
    threads_.emplace_back([this](const std::stop_token& stop) {
      becomeBackgroundThread();
      work(stop, JobPriority::kPreload);
    });
  }
}

JobPool::~JobPool() {
  for (std::jthread& thread : threads_)
    thread.request_stop();
  threads_.clear();
}

void JobPool::enqueue(std::shared_ptr<detail::JobState> state) {
  Queue& target = queue(state->priority);
  {
    const std::scoped_lock lock(mutex_);
    target.jobs.push_back(std::move(state));
  }
  target.ready.notify_one();
}

void JobPool::remove(const std::shared_ptr<detail::JobState>& state) {
  std::move_only_function<void()> dropped;  // destroyed after the lock, it may hold anything
  const std::scoped_lock lock(mutex_);
  auto& jobs = queue(state->priority).jobs;
  if (std::erase(jobs, state) > 0) dropped = std::move(state->task);
}

void JobPool::reprioritize(const std::shared_ptr<detail::JobState>& state, JobPriority priority) {
  {
    const std::scoped_lock lock(mutex_);
    if (state->priority == priority || std::erase(queue(state->priority).jobs, state) == 0) return;
    state->priority = priority;
    queue(priority).jobs.push_back(state);
  }
  queue(priority).ready.notify_one();
}

void JobPool::post(std::move_only_function<void()> function) {
  QMetaObject::invokeMethod(this, std::move(function), Qt::QueuedConnection);
}

void JobPool::work(const std::stop_token& stop, JobPriority priority) {
  Queue& source = queue(priority);
  while (true) {
    std::move_only_function<void()> task;
    {
      std::unique_lock lock(mutex_);
      if (!source.ready.wait(lock, stop, [&source] { return !source.jobs.empty(); })) return;
      task = std::move(source.jobs.front()->task);
      source.jobs.pop_front();
    }
    task();
  }
}

}  // namespace peek
