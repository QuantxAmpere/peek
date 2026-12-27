#include "core/Format.hpp"

#include <sys/stat.h>
#include <QDateTime>
#include <QLocale>
#include <array>

namespace peek {

using Qt::StringLiterals::operator""_s;

namespace {

// The interface is in English, so its numbers are too.
const QLocale& locale() {
  static const QLocale kLocale(QLocale::English, QLocale::UnitedStates);
  return kLocale;
}

}  // namespace

QString formatSize(std::uint64_t bytes) {
  constexpr std::array kUnits = {"kB", "MB", "GB", "TB", "PB", "EB"};
  if (bytes < 1000) return QString::number(bytes) + (bytes == 1 ? u" byte"_s : u" bytes"_s);
  double value = static_cast<double>(bytes) / 1000;
  std::size_t unit = 0;
  while (value >= 999.5 && unit + 1 < kUnits.size()) {
    value /= 1000;
    ++unit;
  }
  return QString::number(value, 'f', value < 99.95 ? 1 : 0) + u' ' + QLatin1StringView(kUnits.at(unit));
}

QString formatSizeExact(std::uint64_t bytes) {
  return formatCount(bytes) + (bytes == 1 ? u" byte"_s : u" bytes"_s);
}

QString formatCount(std::uint64_t count) {
  return locale().toString(qulonglong{count});
}

QString formatTime(std::int64_t seconds) {
  return locale().toString(QDateTime::fromSecsSinceEpoch(seconds), u"d MMM yyyy, HH:mm"_s);
}

QString formatPermissions(unsigned mode) {
  QString text = u"rwxrwxrwx"_s;
  for (int bit = 0; bit < 9; ++bit) {
    if ((mode & (0400U >> bit)) == 0) text[bit] = u'-';
  }
  const auto special = [&](unsigned flag, int position, char16_t letter) {
    if ((mode & flag) == 0) return;
    const bool executable = text.at(position) != u'-';
    text[position] = executable ? QChar(letter) : QChar(letter).toUpper();
  };
  special(S_ISUID, 2, u's');
  special(S_ISGID, 5, u's');
  special(S_ISVTX, 8, u't');
  return text;
}

QString formatMode(unsigned mode) {
  return QString::number(mode & 07777U, 8).rightJustified(3, u'0');
}

}  // namespace peek
