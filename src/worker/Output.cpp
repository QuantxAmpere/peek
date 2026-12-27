#include "worker/Output.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;

void print(const QJsonObject& object) {
  const QByteArray line = QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';
  std::fwrite(line.constData(), 1, static_cast<std::size_t>(line.size()), stdout);
  std::fflush(stdout);
}

}  // namespace

void Output::progress(double part) {
  print({{"progress"_L1, part}});
}

void Output::block(QLatin1StringView what, qint64 offset, qint64 size) {
  print({{what, QJsonArray{offset, size}}});
}

void Output::done() {
  print({{"done"_L1, true}});
}

void Output::error(const QString& what, bool isTooLarge) {
  QJsonObject object = {{"error"_L1, what}};
  if (isTooLarge) object.insert("kind"_L1, "tooLarge"_L1);
  print(object);
}

}  // namespace peek
