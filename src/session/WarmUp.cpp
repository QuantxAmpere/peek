#include "session/WarmUp.hpp"

#include <chrono>

#include "core/Trace.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using std::chrono_literals::operator""ms;
using std::chrono_literals::operator""s;

constexpr auto kAfterStart = 2s;
constexpr auto kBetweenSteps = 50ms;  // lets events in, such as Space
constexpr auto kWhileBusy = 200ms;

}  // namespace

WarmUp::WarmUp(std::function<bool()> isIdle, QObject* parent) : QObject(parent), isIdle_(std::move(isIdle)) {
  timer_.setSingleShot(true);
  connect(&timer_, &QTimer::timeout, this, &WarmUp::next);
}

void WarmUp::add(QByteArray name, std::function<void()> step) {
  steps_.push_back({.name = std::move(name), .run = std::move(step)});
}

void WarmUp::start() {
  timer_.start(kAfterStart);
}

void WarmUp::next() {
  if (!isIdle_()) {
    timer_.start(kWhileBusy);
    return;
  }
  if (!steps_.empty()) {
    const Step step = std::move(steps_.front());
    steps_.pop_front();
    const std::int64_t start = monotonicNs();
    step.run();
    trace::event("warm_up", {{"step"_L1, QString::fromUtf8(step.name)},
                             {"ms"_L1, static_cast<double>(monotonicNs() - start) / 1e6}});
  }
  if (steps_.empty()) {
    Q_EMIT done();
  } else {
    timer_.start(kBetweenSteps);
  }
}

}  // namespace peek
