#pragma once

#include <QString>
#include <QStringView>
#include <optional>

namespace peek {

// How some characters of an Office file look, as far as a draft shows it. What is not said comes from around
// them.
struct RunLook {
  std::optional<double> size;  // points
  std::optional<bool> isBold;
  std::optional<bool> isItalic;
  std::optional<bool> isUnderlined;
  std::optional<bool> isStruck;
  int shift = 0;  // 1: above the line, -1: below it
  QString color;  // "#rrggbb"
  QString font;

  // What `other` says replaces what is known.
  void add(const RunLook& other);
  QString css() const;
  // A piece of text as HTML.
  QString html(const QString& text) const;
};

// The space around a paragraph, for lengths in points. HTML in Qt knows only pixels there.
struct BlockSpace {
  double before = 0;
  double after = 0;
  double left = 0;
  double right = 0;
  double indent = 0;  // of the first line; negative: it begins further to the left

  QString css() const;
};

// "2.5cm", "1in", "12pt" in points. 0 if it is no length.
double pointsOf(QStringView length);

}  // namespace peek
