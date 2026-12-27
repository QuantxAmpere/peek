#include "viewers/office/NumberFormat.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <initializer_list>
#include <limits>
#include <random>
#include <string>
#include <tuple>

using namespace peek;
using Qt::StringLiterals::operator""_s;

namespace {

// The code, the number, and how it is written.
using Row = std::tuple<QStringView, double, QStringView>;

void expect(QStringView code, double value, QStringView expected, bool is1904 = false) {
  INFO("code: " << code.toString().toStdString() << ", value: " << value);
  const QString actual = NumberFormat(code).number(value, is1904);
  CHECK(actual.toStdString() == expected.toString().toStdString());
}

void expectRows(std::initializer_list<Row> rows) {
  for (const auto& [code, value, expected] : rows)
    expect(code, value, expected);
}

}  // namespace

TEST_CASE("Sections choose the number for positive, negative and zero") {
  expectRows({
      {u"0", 1, u"1"},
      {u"0", -1, u"-1"},
      {u"0;(0)", -2, u"(2)"},
      {u"0;(0)", 2, u"2"},
      {u"0;(0)", 0, u"0"},
      {u"0;-0;\"zero\"", 0, u"zero"},
      {u"0;;", -3, u""},
      {u";;;", 5, u""},
      {u"0.00", -0.001, u"0.00"},
      {u"0", -0.4, u"0"},
      {u"#,##0,", -400, u"0"},
  });
}

TEST_CASE("Conditions pick the first section that holds") {
  const QStringView code = u"[>=100]0\" big\";[<0]0\" neg\";0\" small\"";
  expectRows({
      {code, 150, u"150 big"},
      {code, -5, u"-5 neg"},
      {code, 7, u"7 small"},
      {u"[<>0]\"x\"0;\"zero\"", 0, u"zero"},
      {u"[=5]\"five\";0", 5, u"five"},
  });
}

TEST_CASE("Literals in quotes, escapes, underscores and asterisks") {
  expectRows({
      {u"\"text\"0", 5, u"text5"},
      {u"\\k0", 5, u"k5"},
      {u"0_)", 5, u"5 "},
      {u"0*-", 5, u"5"},
      {u"$#,##0", 1234, u"$1,234"},
      {u"0 €", 5, u"5 €"},
      {u"0 ✓", 5, u"5 ✓"},
      {u"0 \"kg\"", 5, u"5 kg"},
      {u"[$€-407]0", 5, u"€5"},
      {u"[$-409]0", 5, u"5"},
      {u"[Red]0", 5, u"5"},
      {u"[Color 3]0", 5, u"5"},
      {u"0%", 0.5, u"50%"},
  });
}

TEST_CASE("Digit placeholders, thousands and decimals") {
  expectRows({
      {u"#,##0.00", 1234.5, u"1,234.50"},
      {u"#,##0", 1234567, u"1,234,567"},
      {u"#", 0, u""},
      {u"0", 0, u"0"},
      {u"#.##", 0.5, u".5"},
      {u"0.##", 1, u"1."},
      {u"#.00", 0.5, u".50"},
      {u"00.0", 5, u"05.0"},
      {u"0.0??", 1.5, u"1.5  "},
      {u"0.00", 1.23456, u"1.23"},
      {u"0", 1234, u"1234"},
  });
}

TEST_CASE("Rounding is half away from zero, and 1.005 rounds up as in a sheet") {
  expectRows({
      {u"0", 2.5, u"3"},
      {u"0", -2.5, u"-3"},
      {u"0", 0.5, u"1"},
      {u"0", 1.4999, u"1"},
      {u"0.00", 1.005, u"1.01"},
      {u"0.00", 0.125, u"0.13"},
  });
}

TEST_CASE("Literals between digit placeholders stay in place") {
  expectRows({
      {u"000\\-0000", 5551234, u"555-1234"},
      {u"(000) 000-0000", 5551234567, u"(555) 123-4567"},
      {u"(000) 000-0000", 5551234, u"(000) 555-1234"},
  });
}

TEST_CASE("Percent, and commas after the digits divide by a thousand each") {
  expectRows({
      {u"0.0%", 0.256, u"25.6%"},
      {u"0%", 0.5, u"50%"},
      {u"#,##0,", 1234567, u"1,235"},
      {u"0,,", 12500000, u"13"},
      {u"0.0,,\"M\"", 12500000, u"12.5M"},
      {u"0,", 4500, u"5"},
  });
}

TEST_CASE("Exponents, engineering notation and the exponent sign") {
  expectRows({
      {u"0.00E+00", 12345, u"1.23E+04"},
      {u"0.00E+00", -12345, u"-1.23E+04"},
      {u"0.00E-00", 0.00123, u"1.23E-03"},
      {u"0.00E+00", 9.999, u"1.00E+01"},
      {u"##0.0E+0", 12345, u"12.3E+3"},
      {u"##0.0E+0", 0.00123, u"1.2E-3"},
      {u"0E+0", 0, u"0E+0"},
  });
}

TEST_CASE("General shows up to ten significant digits and switches to scientific at the ends") {
  expectRows({
      {u"General", 1234.5678, u"1234.5678"},
      {u"General", 1.0 / 3, u"0.3333333333"},
      {u"General", 1e11, u"1E+11"},
      {u"General", 123456789012, u"1.23457E+11"},
      {u"General", 1e-10, u"1E-10"},
      {u"General", 0.000123, u"0.000123"},
      {u"General", -42, u"-42"},
      {u"General", 0, u"0"},
      {u"General", 1234567890.123, u"1234567890"},
      {u"General", 1e10, u"10000000000"},
      {u"\"Value: \"General", 5, u"Value: 5"},
      {u"", 1.5, u"1.5"},
  });
}

TEST_CASE("Fractions with one or two digit denominators and a fixed one") {
  expectRows({
      {u"# ?/?", 0.5, u" 1/2"},
      {u"# ?/?", 1.25, u"1 1/4"},
      {u"# ?/?", -1.5, u"-1 1/2"},
      {u"# ?\?/?\?", 0.3333, u"  1/ 3"},
      {u"# ?/8", 0.375, u" 3/8"},
      {u"?/?", 2.5, u"5/2"},
      {u"?/?", 0.25, u"1/4"},
  });
}

TEST_CASE("Dates from serial numbers, including Excel's 1900 leap day") {
  expectRows({
      {u"yyyy-mm-dd", 44927, u"2023-01-01"},
      {u"dd.mm.yyyy", 1, u"01.01.1900"},
      {u"dd.mm.yyyy", 59, u"28.02.1900"},
      {u"dd.mm.yyyy", 60, u"29.02.1900"},
      {u"dd.mm.yyyy", 61, u"01.03.1900"},
      {u"yyyy-mm-dd", 0, u"1899-12-31"},
      {u"d mmmm yyyy", 44927, u"1 January 2023"},
      {u"dddd", 44927, u"Sunday"},
      {u"ddd", 44927, u"Sun"},
      {u"mmmmm", 44927, u"J"},
      {u"yy", 44927, u"23"},
      {u"mmm-yy", 44927, u"Jan-23"},
      {u"m/d/yyyy", 44927, u"1/1/2023"},
      {u"YYYY-MM-DD", 44927, u"2023-01-01"},
      {u"yyyy", -1, u"########"},
  });
}

TEST_CASE("Dates counted from 1904") {
  expect(u"yyyy-mm-dd", 0, u"1904-01-01", true);
  expect(u"yyyy-mm-dd", 1, u"1904-01-02", true);
  expect(u"dddd", 0, u"Friday", true);
}

TEST_CASE("Times, minutes after an hour or before a second, and elapsed time") {
  expectRows({
      {u"h:mm", 0.75, u"18:00"},
      {u"h:mm AM/PM", 0.75, u"6:00 PM"},
      {u"h:mm:ss AM/PM", 0.5, u"12:00:00 PM"},
      {u"h:mm:ss AM/PM", 0, u"12:00:00 AM"},
      {u"h A/P", 0.75, u"6 P"},
      {u"h:m", 0.5, u"12:0"},
      {u"hh:mm:ss.00", 0.99999999, u"00:00:00.00"},
      {u"hh:mm", 0.999999, u"00:00"},
      {u"mm:ss.0", 59.9999999 / 86400, u"01:00.0"},
      {u"[h]:mm:ss", 1.5, u"36:00:00"},
      {u"[ss]", 1, u"86400"},
  });
}

TEST_CASE("Built-in formats by their number") {
  CHECK(NumberFormat::builtIn(1).number(2.5).toStdString() == "3");
  CHECK(NumberFormat::builtIn(2).number(3.14159).toStdString() == "3.14");
  CHECK(NumberFormat::builtIn(3).number(1234567).toStdString() == "1,234,567");
  CHECK(NumberFormat::builtIn(4).number(1234.5).toStdString() == "1,234.50");
  CHECK(NumberFormat::builtIn(9).number(0.5).toStdString() == "50%");
  CHECK(NumberFormat::builtIn(10).number(0.1234).toStdString() == "12.34%");
  CHECK(NumberFormat::builtIn(11).number(12345).toStdString() == "1.23E+04");
  CHECK(NumberFormat::builtIn(12).number(0.5).toStdString() == " 1/2");
  CHECK(NumberFormat::builtIn(13).number(0.3333).toStdString() == "  1/ 3");
  CHECK(NumberFormat::builtIn(14).number(44927).toStdString() == "2023-01-01");
  CHECK(NumberFormat::builtIn(15).number(44927).toStdString() == "1-Jan-23");
  CHECK(NumberFormat::builtIn(16).number(44927).toStdString() == "1-Jan");
  CHECK(NumberFormat::builtIn(17).number(44927).toStdString() == "Jan-23");
  CHECK(NumberFormat::builtIn(18).number(0.75).toStdString() == "6:00 PM");
  CHECK(NumberFormat::builtIn(19).number(0.75).toStdString() == "6:00:00 PM");
  CHECK(NumberFormat::builtIn(20).number(0.5).toStdString() == "12:00");
  CHECK(NumberFormat::builtIn(21).number(0.5).toStdString() == "12:00:00");
  CHECK(NumberFormat::builtIn(22).number(44927.5).toStdString() == "2023-01-01 12:00");
  CHECK(NumberFormat::builtIn(37).number(1234).toStdString() == "1,234 ");
  CHECK(NumberFormat::builtIn(37).number(-1234).toStdString() == "(1,234)");
  CHECK(NumberFormat::builtIn(38).number(-5).toStdString() == "(5)");
  CHECK(NumberFormat::builtIn(39).number(-1234.5).toStdString() == "(1,234.50)");
  CHECK(NumberFormat::builtIn(40).number(1234.5).toStdString() == "1,234.50");
  CHECK(NumberFormat::builtIn(41).number(1234).toStdString() == " 1,234 ");
  CHECK(NumberFormat::builtIn(41).number(-1234).toStdString() == " (1,234)");
  CHECK(NumberFormat::builtIn(42).number(1234).toStdString() == " $1,234 ");
  CHECK(NumberFormat::builtIn(43).number(1234.5).toStdString() == " 1,234.50 ");
  CHECK(NumberFormat::builtIn(44).number(1234.5).toStdString() == " $1,234.50 ");
  CHECK(NumberFormat::builtIn(45).number(1.0 / 48).toStdString() == "30:00");
  CHECK(NumberFormat::builtIn(46).number(1.5).toStdString() == "36:00:00");
  CHECK(NumberFormat::builtIn(47).number(1.0 / 48 + 0.5 / 86400).toStdString() == "30:00.5");
  CHECK(NumberFormat::builtIn(48).number(12345).toStdString() == "12.3E+3");
  CHECK(NumberFormat::builtIn(49).text(u"abc"_s).toStdString() == "abc");
  CHECK(NumberFormat::builtIn(0).number(1.5).toStdString() == "1.5");
  CHECK(NumberFormat::builtIn(999).number(1.5).toStdString() == "1.5");
}

TEST_CASE("A code tells whether it has a date") {
  CHECK(NumberFormat::builtIn(14).isDate());
  CHECK(NumberFormat::builtIn(45).isDate());
  CHECK(NumberFormat(u"[h]:mm").isDate());
  CHECK_FALSE(NumberFormat::builtIn(2).isDate());
  CHECK_FALSE(NumberFormat::builtIn(49).isDate());
  CHECK_FALSE(NumberFormat(u"General").isDate());
  CHECK_FALSE(NumberFormat(u"#,##0;\"yyyy\"").isDate());
}

TEST_CASE("The fourth section, or the code itself, gives a text") {
  CHECK(NumberFormat(u"0;0;0;\"<\"@\">\"").text(u"abc"_s).toStdString() == "<abc>");
  CHECK(NumberFormat(u"\"Name: \"@").text(u"bob"_s).toStdString() == "Name: bob");
  CHECK(NumberFormat(u"0").text(u"x"_s).toStdString() == "x");
  CHECK(NumberFormat(u"0;0;0;").text(u"x"_s).toStdString().empty());
}

TEST_CASE("Values that are not finite show an error") {
  CHECK(NumberFormat(u"0").number(std::numeric_limits<double>::quiet_NaN()).toStdString() == "#NUM!");
  CHECK(NumberFormat(u"0").number(std::numeric_limits<double>::infinity()).toStdString() == "#NUM!");
  CHECK(NumberFormat(u"yyyy").number(-std::numeric_limits<double>::infinity()).toStdString() == "#NUM!");
}

TEST_CASE("Broken codes show something and never crash") {
  expect(u"\"abc", 5, u"abc");
  expect(u"0\\", 5, u"5");
  expect(u"[<0", 5, u"[<5");
  expect(u"0_", 5, u"5");
  expect(u"0E+", 5, u"5E+");
  expect(u"0/", 0.5, u"1/");
  expect(u"\"\"0", 5, u"5");
  expect(u"[$0", 5, u"[$5");
  CHECK(NumberFormat(u"0.0,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,,").number(1e300).size() > 0);
  expect(u"yyyy", 1e300, u"########");
  expect(u"General", 1e308, u"1E+308");
  CHECK(NumberFormat(u"0").number(1e300).size() == 301);
}

TEST_CASE("Random codes never crash or read out of bounds") {
  const std::u16string alphabet = u"0#?.,%E+-/\\\"[]_*;@ymdhsapgeneral$€ <>=~(){}!&'0123456789";
  std::mt19937 random(12345);
  const double values[] = {0, -1.5, 1e-12, 12345.678, 44927.5, -44927.25, 1e300, -1e300, 0.999999999, 2.5};
  for (int round = 0; round < 3000; ++round) {
    std::u16string code;
    const auto length = random() % 24;
    for (unsigned k = 0; k < length; ++k)
      code.push_back(alphabet[random() % alphabet.size()]);
    const NumberFormat format{QStringView(code.data(), static_cast<qsizetype>(code.size()))};
    for (const double value : values) {
      (void)format.number(value, round % 2 == 0);
    }
    (void)format.text(u"text"_s);
  }
  CHECK(true);
}
