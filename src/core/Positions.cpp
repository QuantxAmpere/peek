#include "core/Positions.hpp"

#include <QDateTime>
#include <QFile>
#include <algorithm>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;

constexpr qsizetype kMost = 500;
constexpr auto kTime = "time"_L1;

double timeOf(const QJsonValue& place) {
  return place.toObject().value(kTime).toDouble();
}

}  // namespace

QJsonObject Positions::find(const QByteArray& path) const {
  QJsonObject place = file_.value(QFile::decodeName(path)).toObject();
  place.remove(kTime);
  return place;
}

void Positions::remember(const QByteArray& path, QJsonObject place) {
  if (place == find(path)) return;
  place.insert(kTime, static_cast<double>(QDateTime::currentMSecsSinceEpoch()));
  file_.setValue(QFile::decodeName(path), place);
  const QJsonObject& all = file_.values();
  if (all.size() <= kMost) return;
  auto oldest = all.begin();
  for (auto each = all.begin(); each != all.end(); ++each) {
    if (timeOf(each.value()) < timeOf(oldest.value())) oldest = each;
  }
  file_.remove(oldest.key());
}

}  // namespace peek
