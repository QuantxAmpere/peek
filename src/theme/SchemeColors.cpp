#include "theme/SchemeColors.hpp"

#include <QList>

namespace peek {
namespace {

// "154,48,42"
QColor fromNumbers(const QByteArray& text) {
  const QList<QByteArray> parts = text.split(',');
  if (parts.size() < 3) return {};
  return {parts[0].trimmed().toInt(), parts[1].trimmed().toInt(), parts[2].trimmed().toInt()};
}

}  // namespace

std::optional<SchemeColors> SchemeColors::parse(const QByteArray& scheme) {
  SchemeColors result;
  bool isWindow = false;
  for (const QByteArray& bytes : scheme.split('\n')) {
    const QByteArray line = bytes.trimmed();
    if (line.startsWith('[')) isWindow = line == "[Colors:Window]";
    const qsizetype equals = line.indexOf('=');
    if (!isWindow || equals < 0) continue;
    const QByteArray key = line.first(equals).trimmed();
    const QColor color = fromNumbers(line.sliced(equals + 1));
    if (key == "BackgroundNormal") result.background = color;
    if (key == "ForegroundInactive") result.inactive = color;
    if (key == "ForegroundNegative") result.negative = color;
    if (key == "ForegroundNeutral") result.neutral = color;
    if (key == "ForegroundPositive") result.positive = color;
    if (key == "ForegroundLink") result.link = color;
  }
  const bool isComplete = result.background.isValid() && result.inactive.isValid() && result.negative.isValid() && result.neutral.isValid() && result.positive.isValid();
  if (!isComplete) return std::nullopt;
  return result;
}

}  // namespace peek
