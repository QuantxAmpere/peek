#pragma once

#include <QString>
#include <QStringView>
#include <cstdint>
#include <vector>

namespace peek {

// A piece of the code of a number format.
// `ch` is the placeholder (0 # ?), the sign of an exponent, the unit of an elapsed time ([h] [m] [s]) or
// the comparison of a condition ('<' '>' '=' 'l' for <= 'g' for >= 'n' for <>). `count` is the width of a
// run of letters or placeholders, the digits of a fraction, or the fixed denominator of a slash. `value` is
// the limit of a condition.
struct FormatToken {
  enum class Kind : std::uint8_t {
    kLiteral,
    kDigit,
    kPoint,
    kComma,
    kThousands,
    kScale,
    kPercent,
    kExponent,
    kSlash,
    kText,
    kCondition,
    kSeparator,
    kYear,
    kMonth,
    kMinute,
    kDay,
    kHour,
    kSecond,
    kFraction,
    kElapsed,
    kAmPm,
    kGeneral,
  };

  Kind kind = Kind::kLiteral;
  QString text = {};
  char ch = '\0';
  int count = 0;
  double value = 0;
};

// What stands between two semicolons: how to write positive numbers, negative ones, and so on.
struct FormatSection {
  std::vector<FormatToken> tokens;
  bool isConditional = false;
  char comparison = '=';
  double limit = 0;
  bool hasDate = false;
  bool hasGeneral = false;
  bool hasText = false;
  bool hasAmPm = false;
  bool hasSecond = false;
  bool hasMinute = false;
  bool hasHour = false;
  bool hasThousands = false;
  int pointIndex = -1;
  int exponentIndex = -1;
  int slashIndex = -1;
  int fractionDigits = 0;
  int scaleCount = 0;
  int percentCount = 0;
};

// `#,##0.00;[Red]-#,##0.00;"-"`, taken apart. At least one section, at most four.
std::vector<FormatSection> readFormatCode(QStringView code);

}  // namespace peek
