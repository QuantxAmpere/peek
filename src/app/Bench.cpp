#include "app/Bench.hpp"

#include <QGuiApplication>
#include <QJsonDocument>
#include <QScreen>
#include <QTextStream>
#include <QWheelEvent>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using std::chrono_literals::operator""ms;

constexpr auto kPoll = 20ms;
constexpr auto kStep = 30ms;      // a wheel that is turned fast
constexpr int kStepsOneWay = 45;  // from all of it to 73 times as large
constexpr int kRounds = 4;        // in and out twice
constexpr int kWheelStep = 120;
constexpr auto kAtRest = 400ms;

double rounded(double value) {
  return std::round(value * 100) / 100;
}

}  // namespace

Bench::Bench(Daemon& daemon, QByteArray uri) : daemon_(daemon), uri_(std::move(uri)) {}

void Bench::start() {
  sinceStart_.start();
  daemon_.preview(std::nullopt, {uri_}, 0);
  connect(&timer_, &QTimer::timeout, this, &Bench::waitForContent);
  timer_.start(kPoll);
}

void Bench::waitForContent() {
  const QString stage = daemon_.state().value("stage"_L1).toString();
  if (stage == "failed"_L1) QGuiApplication::exit(1);
  if (stage != "ready"_L1) return;
  loadedAfter_ = static_cast<double>(sinceStart_.nsecsElapsed()) / 1e6;
  timer_.stop();
  // Directly from the render thread, so that a busy GUI thread does not falsify the time.
  connect(
      &daemon_.window(), &QQuickWindow::frameSwapped, this,
      [this] {
        if (!isMeasuring_) return;
        if (sinceFrame_.isValid()) frames_.push_back(static_cast<double>(sinceFrame_.nsecsElapsed()) / 1e6);
        sinceFrame_.start();
      },
      Qt::DirectConnection);
  QTimer::singleShot(kAtRest, this, [this] {
    frames_.reserve(4096);
    isMeasuring_ = true;
    disconnect(&timer_, nullptr, this, nullptr);
    connect(&timer_, &QTimer::timeout, this, &Bench::step);
    timer_.setTimerType(Qt::PreciseTimer);
    timer_.start(kStep);
  });
}

void Bench::step() {
  if (steps_ == kStepsOneWay * kRounds) {
    timer_.stop();
    isMeasuring_ = false;
    QTimer::singleShot(kAtRest, this, &Bench::finish);
    return;
  }
  const bool isIn = (steps_ / kStepsOneWay) % 2 == 0;
  ++steps_;
  PreviewWindow& window = daemon_.window();
  // Not the middle, so that the picture moves as well.
  const QPointF at(window.width() * 0.4, window.height() * 0.6);
  QWheelEvent event(at, window.mapToGlobal(at), {}, {0, isIn ? kWheelStep : -kWheelStep}, Qt::NoButton,
                    Qt::NoModifier, Qt::NoScrollPhase, false);
  QCoreApplication::sendEvent(&window, &event);
}

void Bench::finish() {
  if (frames_.empty()) {
    QGuiApplication::exit(1);
    return;
  }
  const double period = 1000 / daemon_.window().screen()->refreshRate();
  int missed = 0;
  int inARow = 0;
  int worstRow = 0;
  for (const double time : frames_) {
    const bool isMissed = time > 1.5 * period;
    // One long frame can miss several.
    inARow = isMissed ? inARow + static_cast<int>(std::lround(time / period)) - 1 : 0;
    missed += isMissed ? 1 : 0;
    worstRow = std::max(worstRow, inARow);
  }
  std::ranges::sort(frames_);
  const auto at = [this](double part) {
    return rounded(frames_[static_cast<std::size_t>(part * static_cast<double>(frames_.size() - 1))]);
  };
  const auto count = static_cast<double>(frames_.size());
  const QJsonObject result = {{"loadedMs"_L1, rounded(loadedAfter_)},
                              {"frames"_L1, count},
                              {"refreshMs"_L1, rounded(period)},
                              {"medianMs"_L1, at(0.5)},
                              {"p99Ms"_L1, at(0.99)},
                              {"maxMs"_L1, at(1)},
                              {"missedPercent"_L1, rounded(100 * missed / count)},
                              {"missedInARow"_L1, worstRow},
                              {"zoom"_L1, daemon_.state().value("zoom"_L1)},
                              {"memory"_L1, daemon_.state().value("memory"_L1)}};
  QTextStream(stdout) << QJsonDocument(result).toJson(QJsonDocument::Compact) << '\n';
  QGuiApplication::exit(0);
}

}  // namespace peek
