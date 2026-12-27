#include "viewers/archive/Names.hpp"

#include <QString>
#include <QUtf8StringView>

namespace peek {
namespace {

constexpr std::u16string_view kUpperHalf =
    u"ÇüéâäàåçêëèïîìÄÅÉæÆôöòûùÿÖÜ¢£¥₧ƒáíóúñÑªº¿⌐¬½¼¡«»░▒▓│┤╡╢╖╕╣║╗╝╜╛┐└┴┬├─┼╞╟╚╔╩╦╠═╬╧╨╤╥╙╘╒╓╫╪┘┌█▄▌▐▀αßΓπΣσµ"
    u"τΦΘΩδ∞φε∩≡±"
    u"≥≤⌠⌡÷≈°∙·√ⁿ²■\u00a0";
static_assert(kUpperHalf.size() == 128);

}  // namespace

QByteArray nameToUtf8(QByteArrayView name, OldEncoding otherwise) {
  if (QUtf8StringView(name).isValidUtf8()) return name.toByteArray();
  if (otherwise == OldEncoding::kLatin1) return QString::fromLatin1(name).toUtf8();
  QString text;
  text.reserve(name.size());
  for (const char each : name) {
    const auto byte = static_cast<unsigned char>(each);
    text += byte < 0x80 ? QChar(char16_t{byte}) : QChar(kUpperHalf[byte - 0x80U]);
  }
  return text.toUtf8();
}

}  // namespace peek
