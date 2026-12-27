#include "text/LuaPattern.hpp"

#include <QString>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

// The inside of a [] for a class like %a, empty if it is none.
QLatin1StringView classOf(char letter) {
  switch (letter) {
    case 'a':
      return "a-zA-Z"_L1;
    case 'd':
      return "0-9"_L1;
    case 'l':
      return "a-z"_L1;
    case 's':
      return R"(\s)"_L1;
    case 'u':
      return "A-Z"_L1;
    case 'w':
      return "a-zA-Z0-9"_L1;
    case 'x':
      return "0-9a-fA-F"_L1;
    case 'p':
      return R"(!-\/:-@\[-`{-~)"_L1;
    default:
      return {};
  }
}

// What is not in the class.
QLatin1StringView negatedClassOf(char letter) {
  switch (letter) {
    case 'A':
      return R"(\x00-@\[-`{-\x{10FFFF})"_L1;
    case 'D':
      return R"(\x00-\/:-\x{10FFFF})"_L1;
    case 'L':
      return R"(\x00-`{-\x{10FFFF})"_L1;
    case 'S':
      return R"(\S)"_L1;
    case 'U':
      return R"(\x00-@\[-\x{10FFFF})"_L1;
    case 'W':
      return R"(\x00-\/:-@\[-`{-\x{10FFFF})"_L1;
    case 'X':
      return R"(\x00-\/:-@G-`g-\x{10FFFF})"_L1;
    case 'P':
      return R"(\x00- 0-9A-Za-z\x7F-\x{10FFFF})"_L1;
    default:
      return {};
  }
}

QString escaped(char character) {
  return QRegularExpression::escape(QString(QLatin1Char(character)));
}

}  // namespace

QRegularExpression fromLuaPattern(QByteArrayView pattern) {
  QString result;
  bool isInSet = false;
  bool isAfterItem = false;  // whether a quantifier may follow
  for (qsizetype i = 0; i < pattern.size(); ++i) {
    const char character = pattern[i];
    if (character == '%' && i + 1 < pattern.size()) {
      const char next = pattern[++i];
      QLatin1StringView inside = classOf(next);
      if (inside.isEmpty()) inside = negatedClassOf(next);
      if (inside.isEmpty()) {
        result += escaped(next);
      } else {
        result += isInSet ? QString(inside) : u'[' + QString(inside) + u']';
      }
      isAfterItem = true;
    } else if (isInSet) {
      if (character == ']') {
        isInSet = false;
        isAfterItem = true;
        result += u']';
      } else if (character == '-') {
        result += u'-';
      } else {
        result +=
            character == '[' || character == '\\' ? escaped(character) : QString(QLatin1Char(character));
      }
    } else if (character == '[') {
      isInSet = true;
      result += u'[';
      if (i + 1 < pattern.size() && pattern[i + 1] == '^') {
        result += u'^';
        ++i;
      }
      // A ] right at the start belongs to the set.
      if (i + 1 < pattern.size() && pattern[i + 1] == ']') {
        result += "\\]"_L1;
        ++i;
      }
    } else if (character == '-' && isAfterItem) {
      result += "*?"_L1;
      isAfterItem = false;
    } else if ((character == '*' || character == '+' || character == '?') && isAfterItem) {
      result += QLatin1Char(character);
      isAfterItem = false;
    } else if ((character == '^' && i == 0) || (character == '$' && i + 1 == pattern.size()) ||
               character == '(' || character == ')') {
      result += QLatin1Char(character);
      isAfterItem = character == ')';
    } else if (character == '.') {
      result += u'.';
      isAfterItem = true;
    } else {
      result += escaped(character);
      isAfterItem = true;
    }
  }
  return QRegularExpression(result, QRegularExpression::DotMatchesEverythingOption);
}

}  // namespace peek
