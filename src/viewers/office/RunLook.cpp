#include "viewers/office/RunLook.hpp"

#include <array>
#include <utility>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

template <typename T>
void replace(std::optional<T>& value, const std::optional<T>& by) {
  if (by) value = by;
}

}  // namespace

void RunLook::add(const RunLook& other) {
  replace(size, other.size);
  replace(isBold, other.isBold);
  replace(isItalic, other.isItalic);
  replace(isUnderlined, other.isUnderlined);
  replace(isStruck, other.isStruck);
  if (other.shift != 0) shift = other.shift;
  if (!other.color.isEmpty()) color = other.color;
  if (!other.font.isEmpty()) font = other.font;
}

QString RunLook::css() const {
  QString css;
  if (size) css += u"font-size:%1pt;"_s.arg(*size);
  if (isBold) css += *isBold ? u"font-weight:bold;"_s : u"font-weight:normal;"_s;
  if (isItalic) css += *isItalic ? u"font-style:italic;"_s : u"font-style:normal;"_s;
  if (isUnderlined.value_or(false) && isStruck.value_or(false))
    css += u"text-decoration:underline line-through;"_s;
  else if (isUnderlined.value_or(false))
    css += u"text-decoration:underline;"_s;
  else if (isStruck.value_or(false))
    css += u"text-decoration:line-through;"_s;
  if (shift != 0) css += shift > 0 ? u"vertical-align:super;"_s : u"vertical-align:sub;"_s;
  if (!color.isEmpty()) css += u"color:"_s + color + u';';
  if (!font.isEmpty()) css += u"font-family:'"_s + QString(font).remove(u'\'').toHtmlEscaped() + u"';"_s;
  return css;
}

QString RunLook::html(const QString& text) const {
  if (text.isEmpty()) return {};
  const QString escaped = text.toHtmlEscaped();
  const QString style = css();
  return style.isEmpty() ? escaped : u"<span style=\""_s + style + u"\">"_s + escaped + u"</span>"_s;
}

QString BlockSpace::css() const {
  const auto pixels = [](double points) { return QString::number(qRound(points * 96 / 72)); };
  QString css = u"margin-top:"_s + pixels(before) + u"px;margin-bottom:"_s + pixels(after) +
                u"px;margin-left:"_s + pixels(left) + u"px;margin-right:"_s + pixels(right) + u"px;"_s;
  if (indent != 0) css += u"text-indent:"_s + pixels(indent) + u"px;"_s;
  return css;
}

double pointsOf(QStringView length) {
  constexpr std::array<std::pair<QLatin1StringView, double>, 6> kUnits = {{{"cm"_L1, 72 / 2.54},
                                                                           {"mm"_L1, 72 / 25.4},
                                                                           {"in"_L1, 72},
                                                                           {"pt"_L1, 1},
                                                                           {"pc"_L1, 12},
                                                                           {"px"_L1, 0.75}}};
  for (const auto& [name, points] : kUnits) {
    if (length.endsWith(name)) return length.chopped(name.size()).toDouble() * points;
  }
  return 0;
}

}  // namespace peek
