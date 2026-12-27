#pragma once

#include <QCoreApplication>
#include <QElapsedTimer>
#include <chrono>

namespace peek::test {

// Runs the event loop until the condition is true. False if that takes too long.
template <typename Condition>
bool waitFor(Condition condition, std::chrono::milliseconds patience = std::chrono::seconds(5)) {
  QElapsedTimer timer;
  timer.start();
  while (!condition()) {
    if (timer.durationElapsed() > patience) return false;
    QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  }
  return true;
}

// Runs the event loop for a while.
inline void pass(std::chrono::milliseconds duration) {
  waitFor([] { return false; }, duration);
}

}  // namespace peek::test
