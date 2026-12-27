#include "viewers/office/FormatCode.hpp"

#include <algorithm>
#include <initializer_list>
#include <utility>

namespace peek {
namespace {

using Kind = FormatToken::Kind;
using Token = FormatToken;
using Section = FormatSection;

char asciiAt(QStringView code, qsizetype pos) {
  if (pos < 0 || pos >= code.size()) return '\0';
  const char16_t unit = code[pos].unicode();
  return unit < 128 ? static_cast<char>(unit) : '\0';
}

// Every field is set here, which keeps the designated initializers below free of skipped fields.
Token makeToken(Kind kind, QString text = {}, char ch = '\0', int count = 0, double value = 0) {
  return {.kind = kind, .text = std::move(text), .ch = ch, .count = count, .value = value};
}

bool isLetter(char ch) {
  return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
}

// [h] [mm] are elapsed times, [<100] a condition, [$€-407] a currency sign; colors and locale ids show
// nothing.
void readBracketBody(const QString& body, std::vector<Token>& out) {
  if (body.isEmpty()) return;
  const QString lower = body.toLower();
  const QChar first = lower[0];
  if ((first == u'h' || first == u'm' || first == u's') && lower.count(first) == lower.size()) {
    out.push_back(makeToken(Kind::kElapsed, {}, first.toLatin1(), static_cast<int>(lower.size())));
  } else if (first == u'<' || first == u'>' || first == u'=') {
    char comparison = first.toLatin1();
    qsizetype skip = 1;
    if (lower.startsWith(QStringLiteral("<="))) {
      comparison = 'l';
      skip = 2;
    } else if (lower.startsWith(QStringLiteral(">="))) {
      comparison = 'g';
      skip = 2;
    } else if (lower.startsWith(QStringLiteral("<>"))) {
      comparison = 'n';
      skip = 2;
    }
    bool isNumber = false;
    const double limit = body.mid(skip).toDouble(&isNumber);
    if (isNumber) out.push_back(makeToken(Kind::kCondition, {}, comparison, 0, limit));
  } else if (first == u'$') {
    const QString rest = body.mid(1);
    const qsizetype dash = rest.indexOf(u'-');
    const QString currency = dash < 0 ? rest : rest.left(dash);
    if (!currency.isEmpty()) out.push_back({.kind = Kind::kLiteral, .text = currency});
  }
}

qsizetype readBracket(QStringView code, qsizetype pos, std::vector<Token>& out) {
  const qsizetype close = code.indexOf(u']', pos + 1);
  if (close < 0) {
    out.push_back({.kind = Kind::kLiteral, .text = QString(code[pos])});
    return pos + 1;
  }
  readBracketBody(code.mid(pos + 1, close - pos - 1).toString(), out);
  return close + 1;
}

// Month, day, hour, minute and second letters, am/pm and "General"; any other letter is a literal.
qsizetype readWord(QStringView code, qsizetype pos, std::vector<Token>& out) {
  const QStringView rest = code.mid(pos);
  const auto is = [&rest](QStringView word) {
    return rest.left(word.size()).compare(word, Qt::CaseInsensitive) == 0;
  };
  if (is(u"general")) {
    out.push_back(makeToken(Kind::kGeneral));
    return pos + 7;
  }
  if (is(u"am/pm")) {
    out.push_back({.kind = Kind::kAmPm, .text = QStringLiteral("AM/PM")});
    return pos + 5;
  }
  if (is(u"a/p")) {
    out.push_back({.kind = Kind::kAmPm, .text = QStringLiteral("A/P")});
    return pos + 3;
  }
  static constexpr std::pair<char, Kind> kLetters[] = {
      {'y', Kind::kYear}, {'m', Kind::kMonth}, {'d', Kind::kDay}, {'h', Kind::kHour}, {'s', Kind::kSecond}};
  const auto lower = static_cast<char>(asciiAt(code, pos) | 0x20);
  for (const auto& [letter, kind] : kLetters) {
    if (lower != letter) continue;
    qsizetype end = pos;
    while (static_cast<char>(asciiAt(code, end) | 0x20) == letter)
      ++end;
    out.push_back(makeToken(kind, {}, '\0', static_cast<int>(end - pos)));
    return end;
  }
  out.push_back({.kind = Kind::kLiteral, .text = QString(code[pos])});
  return pos + 1;
}

// "ss.00" are fractions of a second; anywhere else the point is the decimal point.
qsizetype readPoint(QStringView code, qsizetype pos, std::vector<Token>& out) {
  if (!out.empty() && out.back().kind == Kind::kSecond && asciiAt(code, pos + 1) == '0') {
    qsizetype end = pos + 1;
    while (asciiAt(code, end) == '0')
      ++end;
    out.push_back(
        makeToken(Kind::kFraction, {}, '\0', static_cast<int>(std::min<qsizetype>(end - pos - 1, 6))));
    return end;
  }
  out.push_back(makeToken(Kind::kPoint));
  return pos + 1;
}

// A slash is a fraction bar only between a digit placeholder and a placeholder or a fixed denominator.
qsizetype readSlash(QStringView code, qsizetype pos, std::vector<Token>& out) {
  const qsizetype next = pos + 1;
  const char ch = asciiAt(code, next);
  const bool isPlaceholder = ch == '0' || ch == '#' || ch == '?';
  const bool isFixed = ch >= '1' && ch <= '9';
  if (out.empty() || out.back().kind != Kind::kDigit || !(isPlaceholder || isFixed)) {
    out.push_back({.kind = Kind::kLiteral, .text = QString(code[pos])});
    return next;
  }
  if (isPlaceholder) {
    out.push_back(makeToken(Kind::kSlash));
    return next;
  }
  int denominator = 0;
  qsizetype end = next;
  for (; asciiAt(code, end) >= '0' && asciiAt(code, end) <= '9'; ++end) {
    if (denominator < 100000000) denominator = denominator * 10 + (asciiAt(code, end) - '0');
  }
  out.push_back(makeToken(Kind::kSlash, {}, '\0', denominator));
  return end;
}

// E+00 and E-00 (an exponent needs at least one zero); a plain E is a literal.
qsizetype readExponent(QStringView code, qsizetype pos, std::vector<Token>& out) {
  const char sign = asciiAt(code, pos + 1);
  qsizetype end = pos + 2;
  while (asciiAt(code, end) == '0')
    ++end;
  if ((sign != '+' && sign != '-') || end == pos + 2) {
    out.push_back({.kind = Kind::kLiteral, .text = QString(code[pos])});
    return pos + 1;
  }
  out.push_back(makeToken(Kind::kExponent, {}, sign, static_cast<int>(end - pos - 2)));
  return end;
}

std::vector<Token> tokenize(QStringView code) {
  std::vector<Token> out;
  const qsizetype size = code.size();
  qsizetype pos = 0;
  while (pos < size) {
    const char ch = asciiAt(code, pos);
    const qsizetype next = pos + 1;
    if (ch == '"') {
      qsizetype close = code.indexOf(u'"', next);
      if (close < 0) close = size;
      out.push_back({.kind = Kind::kLiteral, .text = code.mid(next, close - next).toString()});
      pos = close + 1;
    } else if (ch == '\\' || ch == '_') {  // \x is x; _x is a space as wide as x
      if (next < size) {
        out.push_back(
            {.kind = Kind::kLiteral, .text = ch == '\\' ? QString(code[next]) : QStringLiteral(" ")});
      }
      pos = next + 1;
    } else if (ch == '*') {  // a fill character: shows nothing here
      pos = next + 1;
    } else if (ch == '[') {
      pos = readBracket(code, pos, out);
    } else if (ch == '.') {
      pos = readPoint(code, pos, out);
    } else if (ch == '/') {
      pos = readSlash(code, pos, out);
    } else if (ch == 'E' || ch == 'e') {
      pos = readExponent(code, pos, out);
    } else if (ch == '0' || ch == '#' || ch == '?') {
      out.push_back(makeToken(Kind::kDigit, {}, ch));
      pos = next;
    } else if (isLetter(ch)) {
      pos = readWord(code, pos, out);
    } else {
      const Kind kind = ch == ';'   ? Kind::kSeparator
                        : ch == ',' ? Kind::kComma
                        : ch == '%' ? Kind::kPercent
                        : ch == '@' ? Kind::kText
                                    : Kind::kLiteral;
      out.push_back({.kind = kind, .text = kind == Kind::kLiteral ? QString(code[pos]) : QString()});
      pos = next;
    }
  }
  return out;
}

// Commas between digits group thousands; commas after the last digit divide by 1000 each.
void finishNumeric(Section& section) {
  std::vector<Token>& tokens = section.tokens;
  for (std::size_t pos = 0; pos < tokens.size(); ++pos) {
    if (tokens[pos].kind == Kind::kPoint && section.pointIndex < 0)
      section.pointIndex = static_cast<int>(pos);
    if (tokens[pos].kind == Kind::kExponent && section.exponentIndex < 0) {
      section.exponentIndex = static_cast<int>(pos);
    }
    if (tokens[pos].kind == Kind::kSlash && section.slashIndex < 0)
      section.slashIndex = static_cast<int>(pos);
    if (tokens[pos].kind == Kind::kPercent) ++section.percentCount;
  }
  if (section.exponentIndex >= 0 && section.pointIndex > section.exponentIndex) section.pointIndex = -1;
  const auto end =
      section.exponentIndex >= 0 ? static_cast<std::size_t>(section.exponentIndex) : tokens.size();
  if (section.pointIndex >= 0) {
    for (auto pos = static_cast<std::size_t>(section.pointIndex) + 1; pos < end; ++pos) {
      if (tokens[pos].kind == Kind::kDigit) ++section.fractionDigits;
    }
  }
  for (std::size_t pos = 0; pos < tokens.size(); ++pos) {
    if (tokens[pos].kind != Kind::kComma) continue;
    std::size_t left = pos;
    while (left > 0 && tokens[left - 1].kind == Kind::kScale)
      --left;
    const bool isAfterDigit = left > 0 && tokens[left - 1].kind == Kind::kDigit;
    const bool isBeforeDigit = pos + 1 < tokens.size() && tokens[pos + 1].kind == Kind::kDigit;
    const bool isInteger = section.pointIndex < 0 || std::cmp_less(pos, section.pointIndex);
    if (isAfterDigit && isBeforeDigit && isInteger) {
      tokens[pos].kind = Kind::kThousands;
      section.hasThousands = true;
    } else if (isAfterDigit) {
      tokens[pos].kind = Kind::kScale;
      ++section.scaleCount;
    } else {
      tokens[pos].kind = Kind::kLiteral;
    }
  }
}

// A month is minutes when an hour comes before it or a second after it, ignoring literals in between.
void finishDate(std::vector<Token>& tokens) {
  const auto isSkipped = [](Kind kind) {
    return kind == Kind::kLiteral || kind == Kind::kPoint || kind == Kind::kComma;
  };
  for (std::size_t pos = 0; pos < tokens.size(); ++pos) {
    if (tokens[pos].kind != Kind::kMonth) continue;
    bool isMinute = false;
    for (std::size_t before = pos; before-- > 0;) {
      if (isSkipped(tokens[before].kind)) continue;
      isMinute = tokens[before].kind == Kind::kHour ||
                 (tokens[before].kind == Kind::kElapsed && tokens[before].ch == 'h');
      break;
    }
    for (std::size_t after = pos + 1; !isMinute && after < tokens.size(); ++after) {
      if (isSkipped(tokens[after].kind)) continue;
      isMinute = tokens[after].kind == Kind::kSecond ||
                 (tokens[after].kind == Kind::kElapsed && tokens[after].ch == 's');
      break;
    }
    if (isMinute) tokens[pos].kind = Kind::kMinute;
  }
}

Section makeSection(std::vector<Token> tokens) {
  Section section;
  if (!tokens.empty() && tokens.front().kind == Kind::kCondition) {
    section.isConditional = true;
    section.comparison = tokens.front().ch;
    section.limit = tokens.front().value;
    tokens.erase(tokens.begin());
  }
  section.tokens = std::move(tokens);
  const auto has = [&section](std::initializer_list<Kind> kinds) {
    return std::ranges::any_of(
        section.tokens, [kinds](const Token& token) { return std::ranges::contains(kinds, token.kind); });
  };
  const auto hasElapsed = [&section](char unit) {
    return std::ranges::any_of(section.tokens, [unit](const Token& token) {
      return token.kind == Kind::kElapsed && token.ch == unit;
    });
  };
  section.hasDate = has({Kind::kYear, Kind::kMonth, Kind::kDay, Kind::kHour, Kind::kSecond, Kind::kFraction,
                         Kind::kAmPm, Kind::kElapsed});
  if (section.hasDate) {
    finishDate(section.tokens);
  } else {
    finishNumeric(section);
  }
  section.hasGeneral = has({Kind::kGeneral});
  section.hasText = has({Kind::kText});
  section.hasAmPm = has({Kind::kAmPm});
  section.hasSecond = has({Kind::kSecond}) || hasElapsed('s');
  section.hasMinute = has({Kind::kMinute}) || hasElapsed('m');
  section.hasHour = has({Kind::kHour}) || hasElapsed('h');
  for (const Token& token : section.tokens) {
    if (token.kind == Kind::kFraction) section.fractionDigits = token.count;
  }
  return section;
}

}  // namespace

std::vector<FormatSection> readFormatCode(QStringView code) {
  std::vector<Section> sections;
  std::vector<Token> current;
  for (const Token& token : tokenize(code)) {
    if (token.kind != Kind::kSeparator) {
      current.push_back(token);
      continue;
    }
    sections.push_back(makeSection(std::move(current)));
    current.clear();
  }
  sections.push_back(makeSection(std::move(current)));
  if (sections.size() > 4) sections.resize(4);
  return sections;
}

}  // namespace peek
