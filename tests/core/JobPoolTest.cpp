#include "core/JobPool.hpp"

#include <QThread>
#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <latch>
#include <thread>

#include "Wait.hpp"

using namespace peek;
using std::chrono_literals::operator""ms;

TEST_CASE("Work runs elsewhere, the result arrives here") {
  JobPool pool;
  const QThread* worker = nullptr;
  const QThread* receiver = nullptr;
  const Job job = pool.run(
      JobPriority::kInteractive, &pool, [](const std::stop_token&) { return QThread::currentThread(); },
      [&](const QThread* thread) {
        worker = thread;
        receiver = QThread::currentThread();
      });
  REQUIRE(test::waitFor([&] { return worker != nullptr; }));
  CHECK(worker != QThread::currentThread());
  CHECK(receiver == QThread::currentThread());
}

TEST_CASE("A cancelled job never delivers") {
  bool delivered = false;
  std::atomic<bool> stopped = false;
  std::latch started(1);
  JobPool pool;
  {
    const Job job = pool.run(
        JobPriority::kInteractive, &pool,
        [&](const std::stop_token& stop) {
          started.count_down();
          while (!stop.stop_requested())
            std::this_thread::sleep_for(1ms);
          stopped = true;
          return 1;
        },
        [&](int) { delivered = true; });
    started.wait();
  }
  REQUIRE(test::waitFor([&] { return stopped.load(); }));
  test::pass(20ms);
  CHECK_FALSE(delivered);
}

TEST_CASE("Nothing is delivered to someone who is gone") {
  JobPool pool;
  bool delivered = false;
  bool other = false;
  auto context = std::make_unique<QObject>();
  const Job job = pool.run(
      JobPriority::kInteractive, context.get(), [](const std::stop_token&) { return 1; },
      [&](int) { delivered = true; });
  context.reset();
  const Job second = pool.run(
      JobPriority::kInteractive, &pool,
      [](const std::stop_token&) {
        std::this_thread::sleep_for(20ms);
        return 1;
      },
      [&](int) { other = true; });
  REQUIRE(test::waitFor([&] { return other; }));
  CHECK_FALSE(delivered);
}

TEST_CASE("Partial results come before the last one, in order") {
  JobPool pool;
  QList<int> results;
  const Job job = pool.run(
      JobPriority::kInteractive, &pool,
      [](const std::stop_token&, Emitter<int>& emit) {
        CHECK(emit.due());
        emit(1);
        CHECK_FALSE(emit.due());
        emit(2);
        return 3;
      },
      [&](int value) { results.append(value); });
  REQUIRE(test::waitFor([&] { return results.size() == 3; }));
  CHECK(results == QList<int>{1, 2, 3});
}

TEST_CASE("A waiting preload can become urgent") {
  std::atomic<bool> release = false;  // outlives the pool, whose threads look at it
  JobPool pool;
  const auto block = [&](const std::stop_token& stop) {
    while (!release && !stop.stop_requested())
      std::this_thread::sleep_for(1ms);
    return 0;
  };
  std::vector<Job> blockers;
  blockers.reserve(2);
  for (int i = 0; i < 2; ++i)
    blockers.push_back(pool.run(JobPriority::kPreload, &pool, block, [](int) {}));
  bool done = false;
  Job job = pool.run(
      JobPriority::kPreload, &pool, [](const std::stop_token&) { return 1; }, [&](int) { done = true; });
  test::pass(30ms);
  CHECK_FALSE(done);
  job.setPriority(JobPriority::kInteractive);
  CHECK(test::waitFor([&] { return done; }));
  release = true;
}
