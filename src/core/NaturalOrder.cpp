#include "core/NaturalOrder.hpp"

#include <algorithm>

namespace peek {
namespace {

bool isDigit(char each) {
  return each >= '0' && each <= '9';
}

unsigned char lower(char each) {
  return static_cast<unsigned char>(each >= 'A' && each <= 'Z' ? each - 'A' + 'a' : each);
}

// The number at `at`, without the zeros in front. Moves on behind it.
QByteArrayView number(QByteArrayView text, qsizetype& at) {
  while (at < text.size() && text[at] == '0')
    ++at;
  const qsizetype start = at;
  while (at < text.size() && isDigit(text[at]))
    ++at;
  return text.sliced(start, at - start);
}

}  // namespace

bool comesBefore(QByteArrayView first, QByteArrayView second) {
  qsizetype i = 0;
  qsizetype j = 0;
  while (i < first.size() && j < second.size()) {
    if (isDigit(first[i]) && isDigit(second[j])) {
      const QByteArrayView one = number(first, i);
      const QByteArrayView other = number(second, j);
      if (one.size() != other.size()) return one.size() < other.size();
      if (const int order = one.compare(other); order != 0) return order < 0;
      continue;
    }
    const unsigned char one = lower(first[i++]);
    const unsigned char other = lower(second[j++]);
    if (one != other) return one < other;
  }
  const qsizetype left = first.size() - i;
  const qsizetype otherLeft = second.size() - j;
  if ((left == 0) != (otherLeft == 0)) return left == 0;
  return first.compare(second) < 0;
}

}  // namespace peek
