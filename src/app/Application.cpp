#include "app/Application.hpp"

#include <QEvent>
#include <QMetaObject>
#include <QScopedValueRollback>

#include "core/Trace.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;

constexpr std::int64_t kSlowNs = 8'000'000;

}  // namespace

Application::Application(int& argc, char** argv) : QGuiApplication(argc, argv), watching_(trace::enabled()) {}

bool Application::notify(QObject* receiver, QEvent* event) {
  // Events inside of events count for the outer one.
  if (!watching_ || depth_ > 0) return QGuiApplication::notify(receiver, event);
  const QScopedValueRollback guard(depth_, 1);
  const QLatin1StringView receiverName(receiver->metaObject()->className());  // it may be gone afterwards
  const int type = event->type();
  const std::int64_t start = monotonicNs();
  const bool result = QGuiApplication::notify(receiver, event);
  const std::int64_t duration = monotonicNs() - start;
  if (duration > kSlowNs) {
    trace::event(
        "slow_event",
        {{"receiver"_L1, receiverName}, {"type"_L1, type}, {"ms"_L1, static_cast<double>(duration) / 1e6}});
  }
  return result;
}

}  // namespace peek
