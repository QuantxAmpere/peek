#include "viewers/office/NumberFormat.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <ranges>
#include <string>
#include <utility>

namespace peek {
namespace {

using Kind = FormatToken::Kind;
using Token = FormatToken;
using Section = FormatSection;

// The codes that files name only by a number (numFmtId). 14 is ISO on purpose: the system short date.
constexpr std::pair<int, QStringView> kBuiltIns[] = {
    {1, u"0"},
    {2, u"0.00"},
    {3, u"#,##0"},
    {4, u"#,##0.00"},
    {9, u"0%"},
    {10, u"0.00%"},
    {11, u"0.00E+00"},
    {12, u"# ?/?"},
    {13, u"# ?\?/?\?"},
    {14, u"yyyy-mm-dd"},
    {15, u"d-mmm-yy"},
    {16, u"d-mmm"},
    {17, u"mmm-yy"},
    {18, u"h:mm AM/PM"},
    {19, u"h:mm:ss AM/PM"},
    {20, u"h:mm"},
    {21, u"h:mm:ss"},
    {22, u"yyyy-mm-dd h:mm"},
    {37, u"#,##0 ;(#,##0)"},
    {38, u"#,##0 ;[Red](#,##0)"},
    {39, u"#,##0.00;(#,##0.00)"},
    {40, u"#,##0.00;[Red](#,##0.00)"},
    {41, u"_(* #,##0_);_(* \\(#,##0\\);_(* \"-\"_);_(@_)"},
    {42, u"_(\"$\"* #,##0_);_(\"$\"* \\(#,##0\\);_(\"$\"* \"-\"_);_(@_)"},
    {43, u"_(* #,##0.00_);_(* \\(#,##0.00\\);_(* \"-\"??_);_(@_)"},
    {44, u"_(\"$\"* #,##0.00_);_(\"$\"* \\(#,##0.00\\);_(\"$\"* \"-\"??_);_(@_)"},
    {45, u"mm:ss"},
    {46, u"[h]:mm:ss"},
    {47, u"mm:ss.0"},
    {48, u"##0.0E+0"},
    {49, u"@"},
};

constexpr const char* kMonthNames[] = {"January", "February", "March",     "April",   "May",      "June",
                                       "July",    "August",   "September", "October", "November", "December"};
constexpr const char* kDayNames[] = {"Sunday",   "Monday", "Tuesday", "Wednesday",
                                     "Thursday", "Friday", "Saturday"};

// value = 0.digits × 10^point: the significant digits without trailing zeros, and where the point is.
struct Decimal {
  std::string digits;
  int point = 0;
};

// What the date tokens show of one serial number.
struct DateParts {
  long long serialDays = 0;
  long long elapsedSeconds = 0;
  long long fraction = 0;
  int year = 1900;
  int month = 1;
  int day = 1;
  int weekday = 0;  // 0 is Sunday
  int hour = 0;
  int minute = 0;
  int second = 0;
  bool isPm = false;
};

long long pow10(int exponent) {
  long long result = 1;
  for (int step = 0; step < exponent; ++step)
    result *= 10;
  return result;
}

int floorDiv(int dividend, int divisor) {
  return dividend >= 0 ? dividend / divisor : -((-dividend + divisor - 1) / divisor);
}

std::string twoDigits(long long value) {
  const std::string text = std::to_string(value);
  return text.size() < 2 ? "0" + text : text;
}

QString padded(long long value, int width) {
  return QString::number(value).rightJustified(width, QLatin1Char('0'));
}

// Fifteen significant digits, as a sheet keeps them: 1.005 becomes 1.00500000000000 and rounds up.
Decimal decimalOf(double magnitude) {
  Decimal decimal;
  if (magnitude == 0) return decimal;
  char buffer[64];
  const char* const end =
      std::to_chars(buffer, buffer + sizeof buffer, magnitude, std::chars_format::scientific, 14).ptr;
  const char* const mark = std::find(static_cast<const char*>(buffer), end, 'e');
  for (const char* digit = buffer; digit < mark; ++digit) {
    if (*digit != '.') decimal.digits.push_back(*digit);
  }
  // to_chars does not end the text, so the exponent is read up to `end` only.
  int exponent = 0;
  for (const char* digit = mark + 2; digit < end; ++digit)
    exponent = exponent * 10 + (*digit - '0');
  decimal.point = (mark[1] == '-' ? -exponent : exponent) + 1;
  while (!decimal.digits.empty() && decimal.digits.back() == '0')
    decimal.digits.pop_back();
  return decimal;
}

// Rounds half away from zero, keeping `decimals` digits after the point (before it when negative).
void roundTo(Decimal& decimal, int decimals) {
  const long long keep = static_cast<long long>(decimal.point) + decimals;
  if (keep < 0) {
    decimal = {};
    return;
  }
  if (std::cmp_less(keep, decimal.digits.size())) {
    const auto cut = static_cast<std::size_t>(keep);
    const bool isUp = decimal.digits[cut] >= '5';
    decimal.digits.resize(cut);
    if (isUp) {
      std::size_t at = cut;
      while (at > 0 && decimal.digits[at - 1] == '9')
        decimal.digits[--at] = '0';
      if (at == 0) {
        decimal.digits.insert(0, 1, '1');
        ++decimal.point;
      } else {
        ++decimal.digits[at - 1];
      }
    }
  }
  while (!decimal.digits.empty() && decimal.digits.back() == '0')
    decimal.digits.pop_back();
  if (decimal.digits.empty()) decimal.point = 0;
}

// The digit of 10^power.
char digitAt(const Decimal& decimal, int power) {
  const long long at = static_cast<long long>(decimal.point) - 1 - power;
  const auto size = static_cast<long long>(decimal.digits.size());
  return at >= 0 && at < size ? decimal.digits[static_cast<std::size_t>(at)] : '0';
}

std::string integerPart(const Decimal& decimal) {
  std::string text;
  if (decimal.digits.empty()) return text;
  for (int power = decimal.point - 1; power >= 0; --power)
    text.push_back(digitAt(decimal, power));
  return text;
}

std::string decimalsOf(const Decimal& decimal, int count) {
  std::string text;
  for (int position = 1; position <= count; ++position)
    text.push_back(digitAt(decimal, -position));
  return text;
}

// The General format: at most 10 significant digits; scientific from 1e11 on and below 1e-9.
QString generalText(double magnitude) {
  if (magnitude == 0) return QStringLiteral("0");
  Decimal decimal = decimalOf(magnitude);
  if (magnitude >= 1e11 || magnitude < 1e-9) {
    int exponent = decimal.point - 1;
    Decimal mantissa = decimal;
    mantissa.point = 1;
    roundTo(mantissa, 5);
    if (mantissa.point > 1) {
      ++exponent;
      mantissa.point = 1;
    }
    std::string text(1, mantissa.digits[0]);
    if (mantissa.digits.size() > 1) text += "." + mantissa.digits.substr(1);
    text += exponent < 0 ? "E-" : "E+";
    text += twoDigits(std::abs(exponent));
    return QString::fromStdString(text);
  }
  const int decimals = 9 - (decimal.point - 1);
  roundTo(decimal, decimals);
  std::string text = integerPart(decimal);
  if (text.empty()) text = "0";
  std::string fraction = decimalsOf(decimal, std::max(0, decimals));
  while (!fraction.empty() && fraction.back() == '0')
    fraction.pop_back();
  if (!fraction.empty()) text += "." + fraction;
  return QString::fromStdString(text);
}

// The best fraction with a denominator of up to `digits` digits (at most 9999), smallest denominator first.
std::pair<long long, long long> bestFraction(double part, int digits) {
  const long long maxDenominator = pow10(std::min(digits, 4)) - 1;
  std::pair<long long, long long> best{0, 1};
  double bestError = 2;
  for (long long denominator = 1; denominator <= maxDenominator; ++denominator) {
    const long long numerator = std::llround(part * static_cast<double>(denominator));
    const double error = std::fabs(part - static_cast<double>(numerator) / static_cast<double>(denominator));
    if (error < bestError) {
      bestError = error;
      best = {numerator, denominator};
    }
  }
  return best;
}

// Excel counts 1900 as a leap year: serial 60 is 29 February 1900, and below 60 the dates are one day off on
// purpose.
std::chrono::year_month_day dateOf(long long serialDays, bool is1904) {
  using std::chrono::sys_days;
  using std::chrono::year_month_day;
  constexpr auto kDate = [](int year, unsigned month, unsigned day) {
    return year_month_day{std::chrono::year(year), std::chrono::month(month), std::chrono::day(day)};
  };
  const auto offset = std::chrono::days{static_cast<int>(serialDays)};
  if (is1904) return year_month_day{sys_days{kDate(1904, 1, 1)} + offset};
  if (serialDays == 60) return kDate(1900, 2, 29);
  if (serialDays < 60) return year_month_day{sys_days{kDate(1899, 12, 31)} + offset};
  return year_month_day{sys_days{kDate(1899, 12, 30)} + offset};
}

QString placeholderBlank(char ch, bool blankZeros) {
  if (ch == '?') return QStringLiteral(" ");
  if (ch == '0' && !blankZeros) return QStringLiteral("0");
  return {};
}

bool holds(const Section& section, double value) {
  switch (section.comparison) {
    case '<':
      return value < section.limit;
    case 'l':
      return value <= section.limit;
    case '>':
      return value > section.limit;
    case 'g':
      return value >= section.limit;
    case 'n':
      return value != section.limit;
    default:
      return value == section.limit;
  }
}

// The section for `value`; `showsMinus` tells whether its "-" is written in front.
std::size_t pick(const std::vector<Section>& sections, double value, bool& showsMinus) {
  const std::size_t count = sections.size();
  const bool isConditional =
      std::ranges::any_of(sections, [](const Section& section) { return section.isConditional; });
  if (!isConditional) {
    showsMinus = value < 0 && count == 1;
    if (count == 1) return 0;
    if (value < 0) return 1;
    return value == 0 && count >= 3 ? 2 : 0;
  }
  // In a code with conditions every negative number keeps its "-", also in the section for the rest.
  showsMinus = value < 0;
  for (std::size_t index = 0; index < count; ++index) {
    if (!sections[index].isConditional || holds(sections[index], value)) return index;
  }
  return count - 1;
}

QString staticText(const Token& token) {
  switch (token.kind) {
    case Kind::kLiteral:
      return token.text;
    case Kind::kPoint:
      return QStringLiteral(".");
    case Kind::kComma:
      return QStringLiteral(",");
    case Kind::kPercent:
      return QStringLiteral("%");
    case Kind::kSlash:
      return QStringLiteral("/");
    case Kind::kExponent:
      return QStringLiteral("E");
    default:
      return {};
  }
}

QString staticRange(const std::vector<Token>& tokens, std::size_t from, std::size_t to) {
  QString out;
  for (std::size_t pos = from; pos < to; ++pos)
    out += staticText(tokens[pos]);
  return out;
}

// Digits fill the placeholders from the right, leftovers into the leftmost one: "$0" shows "$1234".
QString renderDigits(const std::vector<Token>& tokens, std::size_t from, std::size_t to,
                     const std::string& digits, bool hasThousands, bool blankZeros) {
  std::size_t leftmost = to;
  for (std::size_t pos = from; pos < to && leftmost == to; ++pos) {
    if (tokens[pos].kind == Kind::kDigit) leftmost = pos;
  }
  std::vector<QString> pieces;  // from the right; reversed at the end
  std::size_t next = digits.size();
  std::size_t used = 0;
  const auto put = [&](char ch) {
    if (hasThousands && used > 0 && used % 3 == 0) pieces.push_back(QStringLiteral(","));
    pieces.emplace_back(QChar(QLatin1Char(ch)));
    ++used;
  };
  for (std::size_t pos = to; pos-- > from;) {
    const Token& token = tokens[pos];
    if (token.kind != Kind::kDigit) {
      pieces.push_back(staticText(token));
    } else if (next == 0) {
      pieces.push_back(placeholderBlank(token.ch, blankZeros));
    } else if (pos == leftmost) {
      while (next > 0)
        put(digits[--next]);
    } else {
      put(digits[--next]);
    }
  }
  if (leftmost < to) {  // without a placeholder no digit is shown at all
    while (next > 0)
      put(digits[--next]);
  }
  QString out;
  for (const QString& piece : pieces | std::views::reverse)
    out += piece;
  return out;
}

// Decimals fill the placeholders from the left; trailing insignificant ones are dropped for "#" and "?".
QString renderDecimals(const std::vector<Token>& tokens, std::size_t from, std::size_t to,
                       const std::string& digits) {
  const std::size_t last = digits.find_last_not_of('0');
  QString out;
  std::size_t index = 0;
  for (std::size_t pos = from; pos < to; ++pos) {
    if (tokens[pos].kind != Kind::kDigit) {
      out += staticText(tokens[pos]);
      continue;
    }
    const bool isShown = (last != std::string::npos && index <= last) || tokens[pos].ch == '0';
    const char ch = index < digits.size() ? digits[index] : '0';
    out += isShown ? QString(QChar(QLatin1Char(ch))) : placeholderBlank(tokens[pos].ch, false);
    ++index;
  }
  return out;
}

QString renderGeneral(const Section& section, double magnitude, bool& isZero) {
  isZero = magnitude == 0;
  QString out;
  for (const Token& token : section.tokens) {
    out += token.kind == Kind::kGeneral ? generalText(magnitude) : staticText(token);
  }
  return out;
}

QString renderPlain(const Section& section, double magnitude, bool& isZero) {
  Decimal decimal = decimalOf(magnitude);
  decimal.point +=
      2 * section.percentCount - 3 * section.scaleCount;  // % ×100, a comma after the digits ÷1000
  roundTo(decimal, section.fractionDigits);
  isZero = decimal.digits.empty();
  const std::size_t end = section.tokens.size();
  const auto integerEnd = section.pointIndex >= 0 ? static_cast<std::size_t>(section.pointIndex) : end;
  QString out =
      renderDigits(section.tokens, 0, integerEnd, integerPart(decimal), section.hasThousands, false);
  if (section.pointIndex >= 0) {
    out += QStringLiteral(".");
    out += renderDecimals(section.tokens, integerEnd + 1, end, decimalsOf(decimal, section.fractionDigits));
  }
  return out;
}

// 1.23E+04: the exponent is a multiple of the number of integer placeholders, so "##0.0E+0" is engineering.
QString renderScientific(const Section& section, double magnitude, bool& isZero) {
  const std::vector<Token>& tokens = section.tokens;
  const auto exponentAt = static_cast<std::size_t>(section.exponentIndex);
  const std::size_t integerEnd =
      section.pointIndex >= 0 ? static_cast<std::size_t>(section.pointIndex) : exponentAt;
  int integerPlaceholders = 0;
  for (std::size_t pos = 0; pos < integerEnd; ++pos) {
    if (tokens[pos].kind == Kind::kDigit) ++integerPlaceholders;
  }
  const int step = std::max(1, integerPlaceholders);
  const Decimal base = decimalOf(magnitude);
  const auto mantissaFor = [&](int exponent) {
    Decimal mantissa = base;
    mantissa.point -= exponent;
    roundTo(mantissa, section.fractionDigits);
    return mantissa;
  };
  int exponent = magnitude == 0 ? 0 : floorDiv(base.point - 1, step) * step;
  Decimal mantissa = mantissaFor(exponent);
  if (mantissa.point > step) {  // the rounding carried into a new digit, as in 9.999 → 10.0
    exponent += step;
    mantissa = mantissaFor(exponent);
  }
  isZero = mantissa.digits.empty();
  QString out = renderDigits(tokens, 0, integerEnd, integerPart(mantissa), false, false);
  if (section.pointIndex >= 0) {
    out += QStringLiteral(".");
    out += renderDecimals(tokens, integerEnd + 1, exponentAt, decimalsOf(mantissa, section.fractionDigits));
  }
  out += QStringLiteral("E");
  out += exponent < 0 ? QStringLiteral("-") : tokens[exponentAt].ch == '+' ? QStringLiteral("+") : QString();
  std::string digits = std::to_string(std::abs(exponent));
  while (digits.size() < static_cast<std::size_t>(tokens[exponentAt].count))
    digits.insert(0, 1, '0');
  return out + QString::fromStdString(digits) + staticRange(tokens, exponentAt + 1, tokens.size());
}

// "# ?/?": a whole part, then the best fraction with as many denominator digits as placeholders (or "/8").
QString renderFraction(const Section& section, double magnitude, bool& isZero) {
  const std::vector<Token>& tokens = section.tokens;
  const auto slash = static_cast<std::size_t>(section.slashIndex);
  const bool isFixed = tokens[slash].count > 0;
  std::size_t numeratorStart = slash;
  while (numeratorStart > 0 && tokens[numeratorStart - 1].kind == Kind::kDigit)
    --numeratorStart;
  if (magnitude >= 1e15 || (numeratorStart == 0 && magnitude >= 1e6)) {
    return renderPlain(section, magnitude, isZero);
  }
  std::size_t denominatorEnd = slash + 1;
  while (!isFixed && denominatorEnd < tokens.size() && tokens[denominatorEnd].kind == Kind::kDigit) {
    ++denominatorEnd;
  }
  const double whole = std::floor(magnitude);
  const double part = magnitude - whole;
  auto [numerator, denominator] =
      isFixed ? std::pair<long long, long long>{std::llround(part * tokens[slash].count), tokens[slash].count}
              : bestFraction(part, static_cast<int>(denominatorEnd - slash - 1));
  auto wholeValue = static_cast<long long>(whole);
  if (numerator == denominator) {
    ++wholeValue;
    numerator = 0;
  }
  if (numeratorStart == 0) {  // an improper fraction: "?/?" shows 5/2
    numerator += wholeValue * denominator;
    wholeValue = 0;
  }
  isZero = wholeValue == 0 && numerator == 0;
  const bool blankWhole = wholeValue == 0 && numerator != 0;
  const std::string wholeDigits = wholeValue > 0 ? std::to_string(wholeValue) : isZero ? "0" : "";
  QString out = renderDigits(tokens, 0, numeratorStart, wholeDigits, section.hasThousands, blankWhole);
  if (numerator == 0) {
    out += renderDigits(tokens, numeratorStart, slash, {}, false, true);
  } else {
    out += renderDigits(tokens, numeratorStart, slash, std::to_string(numerator), false, false);
    out += QStringLiteral("/");
    out += isFixed
               ? QString::number(denominator)
               : renderDigits(tokens, slash + 1, denominatorEnd, std::to_string(denominator), false, false);
  }
  return out + staticRange(tokens, denominatorEnd, tokens.size());
}

QString renderNumber(const Section& section, double magnitude, bool& isZero) {
  if (section.hasGeneral) return renderGeneral(section, magnitude, isZero);
  if (section.exponentIndex >= 0) return renderScientific(section, magnitude, isZero);
  if (section.slashIndex >= 0) return renderFraction(section, magnitude, isZero);
  return renderPlain(section, magnitude, isZero);
}

QString dateText(const Token& token, const DateParts& parts) {
  const QString month = QString::fromLatin1(kMonthNames[parts.month - 1]);
  const QString day = QString::fromLatin1(kDayNames[parts.weekday]);
  switch (token.kind) {
    case Kind::kYear:
      return token.count >= 3 ? padded(parts.year, 4) : padded(parts.year % 100, 2);
    case Kind::kMonth:
      if (token.count <= 2) return padded(parts.month, token.count);
      return token.count == 3 ? month.left(3) : token.count == 4 ? month : month.left(1);
    case Kind::kDay:
      if (token.count <= 2) return padded(parts.day, token.count);
      return token.count == 3 ? day.left(3) : day;
    case Kind::kMinute:
      return padded(parts.minute, token.count);
    case Kind::kHour:
      return padded(parts.hour, token.count);
    case Kind::kSecond:
      return padded(parts.second, token.count);
    case Kind::kFraction:
      return QStringLiteral(".") + padded(parts.fraction, token.count);
    case Kind::kElapsed: {
      const long long total = token.ch == 'h'   ? parts.elapsedSeconds / 3600
                              : token.ch == 'm' ? parts.elapsedSeconds / 60
                                                : parts.elapsedSeconds;
      return padded(total, token.count);
    }
    case Kind::kAmPm: {
      const QString marker = parts.isPm ? QStringLiteral("PM") : QStringLiteral("AM");
      return token.text.size() == 5 ? marker : marker.left(1);
    }
    default:
      return staticText(token);
  }
}

QString renderDate(const Section& section, double serial, bool is1904) {
  if (serial > 1e7) return QStringLiteral("########");
  // Round to the smallest unit that is shown, so that 23:59:59.9999 becomes the next day at 00:00:00.
  long long unitsPerDay = 1;
  long long fractionUnits = 1;
  if (section.hasSecond) {
    fractionUnits = pow10(section.fractionDigits);
    unitsPerDay = 86400 * fractionUnits;
  } else if (section.hasMinute) {
    unitsPerDay = 1440;
  } else if (section.hasHour) {
    unitsPerDay = 24;
  }
  const long long ticks = std::llround(serial * static_cast<double>(unitsPerDay));
  DateParts parts;
  parts.serialDays = ticks / unitsPerDay;
  const long long remainder = ticks % unitsPerDay;
  const long long seconds = section.hasSecond ? remainder / fractionUnits : remainder * 86400 / unitsPerDay;
  if (section.hasSecond) parts.fraction = remainder % fractionUnits;
  parts.elapsedSeconds = parts.serialDays * 86400 + seconds;
  const int hour24 = static_cast<int>(seconds / 3600);
  parts.isPm = hour24 >= 12;
  parts.hour = section.hasAmPm ? (hour24 % 12 == 0 ? 12 : hour24 % 12) : hour24;
  parts.minute = static_cast<int>(seconds / 60 % 60);
  parts.second = static_cast<int>(seconds % 60);
  const std::chrono::year_month_day date = dateOf(parts.serialDays, is1904);
  parts.year = static_cast<int>(date.year());
  parts.month = static_cast<int>(static_cast<unsigned>(date.month()));
  parts.day = static_cast<int>(static_cast<unsigned>(date.day()));
  parts.weekday = static_cast<int>((parts.serialDays + (is1904 ? 5 : 6)) % 7);
  QString out;
  for (const Token& token : section.tokens)
    out += dateText(token, parts);
  return out;
}

// Renders the chosen section for the magnitude; `isNegative` is the sign of the value, `showsMinus` whether a
// "-" goes in front.
QString renderSection(const Section& section, double magnitude, bool isNegative, bool showsMinus,
                      bool is1904) {
  if (section.tokens.empty()) return {};
  if (section.hasDate)
    return isNegative ? QStringLiteral("########") : renderDate(section, magnitude, is1904);
  bool isZero = false;
  QString body = renderNumber(section, magnitude, isZero);
  if (showsMinus && !isZero) body.prepend(QLatin1Char('-'));
  return body;
}

}  // namespace

NumberFormat::NumberFormat(QStringView code)
    : sections_(readFormatCode(code.isEmpty() ? QStringView(u"General") : code)) {}

NumberFormat NumberFormat::builtIn(int id) {
  for (const auto& [number, code] : kBuiltIns) {
    if (number == id) return NumberFormat(code);
  }
  return NumberFormat();
}

bool NumberFormat::isDate() const {
  return !sections_.empty() && sections_.front().hasDate;
}

QString NumberFormat::number(double value, bool is1904) const {
  if (!std::isfinite(value)) return QStringLiteral("#NUM!");
  bool showsMinus = false;
  const Section& section = sections_[pick(sections_, value, showsMinus)];
  return renderSection(section, std::fabs(value), value < 0, showsMinus, is1904);
}

QString NumberFormat::text(const QString& value) const {
  const Section* section = nullptr;
  if (sections_.size() >= 4) {
    section = &sections_[3];
  } else if (sections_.size() == 1 && sections_[0].hasText) {
    section = sections_.data();
  }
  if (!section) return value;
  QString out;
  for (const Token& token : section->tokens)
    out += token.kind == Kind::kText ? value : staticText(token);
  return out;
}

}  // namespace peek
