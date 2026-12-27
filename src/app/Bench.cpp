#include "app/Bench.hpp"

#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMouseEvent>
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
constexpr auto kAtRest = 400ms;
constexpr double kRest = 450;       // milliseconds
constexpr double kLongRest = 4000;  // if it is still not sharp by then
constexpr double kMayBeBlank = 300;

double rounded(double value) {
  return std::round(value * 100) / 100;
}

double percentile(std::vector<double> values, double part) {
  if (values.empty()) return 0;
  std::ranges::sort(values);
  return rounded(values[static_cast<std::size_t>(std::ceil(part * static_cast<double>(values.size() - 1)))]);
}

}  // namespace

Bench::Bench(Daemon& daemon, const QByteArray& name, QByteArray uri)
    : daemon_(daemon), uri_(std::move(uri)), script_(benchScript(name)) {
  timer_.setTimerType(Qt::PreciseTimer);
}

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
  loadedAfter_ = now();
  timer_.stop();
  watchSurface();
  QTimer::singleShot(kAtRest, this, &Bench::measure);
}

void Bench::watchSurface() {
  for (auto* surface : daemon_.window().contentItem()->findChildren<TileSurface*>()) {
    if (surface->isVisible() && surface->provider() != nullptr) surface_ = surface;
  }
  if (!surface_) return;
  connect(surface_, &TileSurface::viewChanged, this, [this] { movedAt_ = now(); });
  connect(surface_, &TileSurface::sharpChanged, this, [this] { sharpAt_ = now(); });
  const auto blankChanged = [this] {
    if (surface_->isBlank()) {
      blankSince_ = std::max(now(), loadedAfter_ + kMayBeBlank);
    } else if (blankSince_ >= 0) {
      blank_ += std::max(0.0, now() - blankSince_);
      blankSince_ = -1;
    }
  };
  connect(surface_, &TileSurface::blankChanged, this, blankChanged);
  blankChanged();
}

void Bench::measure() {
  PreviewWindow& window = daemon_.window();
  frames_.reserve(8192);
  // Directly from the render thread, so that a busy GUI thread does not falsify the time.
  connect(
      &window, &QQuickWindow::frameSwapped, this,
      [this] {
        if (!isMeasuring_) return;
        if (sinceFrame_.isValid()) frames_.push_back(static_cast<double>(sinceFrame_.nsecsElapsed()) / 1e6);
        sinceFrame_.start();
      },
      Qt::DirectConnection);
  // Always the next frame, also when nothing moves. Else a pause would look like a missed one.
  connect(&window, &QQuickWindow::frameSwapped, &window, [&window] { window.update(); });
  isMeasuring_ = true;
  window.update();
  disconnect(&timer_, nullptr, this, nullptr);
  connect(&timer_, &QTimer::timeout, this, &Bench::step);
  timer_.start(script_[at_].every);
}

void Bench::step() {
  const BenchStep& step = script_[at_];
  if (done_ < step.times) {
    ++done_;
    if (!step.drag.isNull()) {
      drag(step);
      return;
    }
    PreviewWindow& window = daemon_.window();
    if (step.key != 0) {
      const QChar letter = QLatin1Char(step.key);
      QKeyEvent press(QEvent::KeyPress, letter.toUpper().unicode(), Qt::NoModifier, letter);
      QCoreApplication::sendEvent(&window, &press);
      QKeyEvent release(QEvent::KeyRelease, letter.toUpper().unicode(), Qt::NoModifier, letter);
      QCoreApplication::sendEvent(&window, &release);
    }
    if (step.wheel.isNull()) return;
    // Not the middle, so that the picture moves as well when it is zoomed.
    const QPointF at(window.width() * 0.4, window.height() * 0.6);
    QWheelEvent event(at, window.mapToGlobal(at), {}, step.wheel, Qt::NoButton, step.modifiers,
                      Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(&window, &event);
    return;
  }
  timer_.stop();
  if (!step.drag.isNull()) letGo();
  restingSince_ = now();
  if (step.rests) {
    disconnect(&timer_, nullptr, this, nullptr);
    connect(&timer_, &QTimer::timeout, this, &Bench::rest);
    timer_.start(kPoll);
  } else {
    rest();
  }
}

// The mouse may leave the window: while a button is held, it still gets the events.
void Bench::drag(const BenchStep& step) {
  PreviewWindow& window = daemon_.window();
  if (!isDragging_) {
    const int x = step.from.x();
    draggedTo_ = step.from.isNull() ? QPointF(window.width() * 0.5, window.height() * 0.5)
                                    : QPointF(x < 0 ? window.width() + x : x, step.from.y());
    QMouseEvent press(QEvent::MouseButtonPress, draggedTo_, window.mapToGlobal(draggedTo_), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(&window, &press);
    isDragging_ = true;
  }
  draggedTo_ += step.drag;
  QMouseEvent move(QEvent::MouseMove, draggedTo_, window.mapToGlobal(draggedTo_), Qt::NoButton,
                   Qt::LeftButton, Qt::NoModifier);
  QCoreApplication::sendEvent(&window, &move);
}

void Bench::letGo() {
  PreviewWindow& window = daemon_.window();
  QMouseEvent release(QEvent::MouseButtonRelease, draggedTo_, window.mapToGlobal(draggedTo_), Qt::LeftButton,
                      Qt::NoButton, Qt::NoModifier);
  QCoreApplication::sendEvent(&window, &release);
  isDragging_ = false;
}

void Bench::rest() {
  if (script_[at_].rests) {
    const double rested = now() - std::max(restingSince_, movedAt_);
    const bool isWaiting = surface_ && !surface_->isSharp() && rested < kLongRest;
    if (rested < kRest || isWaiting) return;
    if (surface_) sharpAfter_.push_back(surface_->isSharp() ? std::max(0.0, sharpAt_ - movedAt_) : kLongRest);
  }
  timer_.stop();
  done_ = 0;
  if (++at_ == script_.size()) {
    finish();
    return;
  }
  disconnect(&timer_, nullptr, this, nullptr);
  connect(&timer_, &QTimer::timeout, this, &Bench::step);
  timer_.start(script_[at_].every);
}

void Bench::addFrameTimes(QJsonObject& result) {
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
  const auto count = static_cast<double>(frames_.size());
  result.insert("frames"_L1, count);
  result.insert("refreshMs"_L1, rounded(period));
  result.insert("medianMs"_L1, percentile(frames_, 0.5));
  result.insert("p99Ms"_L1, percentile(frames_, 0.99));
  result.insert("maxMs"_L1, percentile(frames_, 1));
  result.insert("missedPercent"_L1, rounded(100 * missed / std::max(1.0, count)));
  result.insert("missedInARow"_L1, worstRow);
}

void Bench::finish() {
  isMeasuring_ = false;
  if (frames_.empty()) {
    QGuiApplication::exit(1);
    return;
  }
  QJsonObject result = {{"loadedMs"_L1, rounded(loadedAfter_)}};
  addFrameTimes(result);
  if (surface_) {
    result.insert("blankMs"_L1, rounded(blank_));
    result.insert("sharpAfterMs"_L1, percentile(sharpAfter_, 0.95));
    QJsonArray each;
    for (const double time : sharpAfter_)
      each.append(rounded(time));
    result.insert("sharpAfterEachMs"_L1, each);
  }
  const QJsonObject state = daemon_.state();
  result.insert("zoom"_L1, state.value("zoom"_L1));
  result.insert("memory"_L1, state.value("memory"_L1));
  QTextStream(stdout) << QJsonDocument(result).toJson(QJsonDocument::Compact) << '\n';
  QGuiApplication::exit(0);
}

}  // namespace peek
