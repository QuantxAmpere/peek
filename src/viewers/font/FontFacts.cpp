#include "viewers/font/FontFacts.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_FONT_FORMATS_H
#include FT_MULTIPLE_MASTERS_H
#include FT_SFNT_NAMES_H
#include FT_TRUETYPE_IDS_H
#include <unicode/uchar.h>
#include <QStringDecoder>
#include <algorithm>
#include <array>
#include <memory>
#include <span>

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

const QString kPangram = u"The quick brown fox jumps over the lazy dog 0123456789"_s;
constexpr int kMostSampled = 40;

struct FreeVariations {
  FT_Library library;

  void operator()(FT_MM_Var* variations) const { FT_Done_MM_Var(library, variations); }
};

QString decode(const FT_SfntName& name) {
  const QByteArrayView bytes(reinterpret_cast<const char*>(name.string),
                             static_cast<qsizetype>(name.string_len));
  if (name.platform_id == TT_PLATFORM_MACINTOSH) return QString::fromLatin1(bytes).trimmed();
  return QString(QStringDecoder(QStringDecoder::Utf16BE)(bytes)).trimmed();
}

// One of the texts in the font, in English if there is a choice.
QString nameOf(FT_Face face, unsigned id) {
  QString best;
  int bestFit = 0;
  const FT_UInt count = FT_Get_Sfnt_Name_Count(face);
  for (FT_UInt i = 0; i < count; ++i) {
    FT_SfntName name{};
    if (FT_Get_Sfnt_Name(face, i, &name) != 0 || name.name_id != id) continue;
    int fit = 1;
    if (name.platform_id == TT_PLATFORM_MICROSOFT)
      fit = name.language_id == TT_MS_LANGID_ENGLISH_UNITED_STATES ? 4 : 2;
    else if (name.platform_id == TT_PLATFORM_APPLE_UNICODE)
      fit = 3;
    if (fit > bestFit) {
      bestFit = fit;
      best = decode(name);
    }
  }
  return best;
}

QString blockName(char32_t code) {
  const int block = u_getIntPropertyValue(static_cast<UChar32>(code), UCHAR_BLOCK);
  const char* name = u_getPropertyValueName(UCHAR_BLOCK, block, U_LONG_PROPERTY_NAME);
  if (name == nullptr || block == UBLOCK_NO_BLOCK) return u"Other"_s;
  return QString::fromLatin1(name).replace(u'_', u' ');
}

void readGlyphs(FT_Face face, FontFacts& facts) {
  // Fonts of symbols have a table of their own instead of one for Unicode.
  if (FT_Select_Charmap(face, FT_ENCODING_UNICODE) != 0 && face->num_charmaps > 0)
    FT_Set_Charmap(face, face->charmaps[0]);
  std::vector<bool> isKnown(static_cast<std::size_t>(std::max<FT_Long>(0, face->num_glyphs)));
  FT_UInt glyph = 0;
  int last = -1;
  for (FT_ULong code = FT_Get_First_Char(face, &glyph); glyph != 0;
       code = FT_Get_Next_Char(face, code, &glyph)) {
    const int block = u_getIntPropertyValue(static_cast<UChar32>(code), UCHAR_BLOCK);
    if (block != last || facts.blocks.empty())
      facts.blocks.push_back({.name = blockName(static_cast<char32_t>(code)), .glyphs = {}});
    last = block;
    facts.blocks.back().glyphs.push_back({.code = static_cast<char32_t>(code), .glyph = glyph});
    if (glyph < isKnown.size()) isKnown[glyph] = true;
    ++facts.characters;
  }
  GlyphBlock rest{.name = u"Without a character of their own"_s, .glyphs = {}};
  for (std::uint32_t i = 0; i < isKnown.size(); ++i) {
    if (!isKnown[i]) rest.glyphs.push_back({.glyph = i});
  }
  if (!rest.glyphs.empty()) facts.blocks.push_back(std::move(rest));
}

bool canWrite(FT_Face face, const QString& text) {
  return std::ranges::all_of(
      text, [face](QChar each) { return each.isSpace() || FT_Get_Char_Index(face, each.unicode()) != 0; });
}

// The first letters that it has, whatever the script is; else whatever it has.
QString firstLetters(const FontFacts& facts, int most) {
  QString letters;
  QString anything;
  QString plain;  // digits and the like, which say little about a font of pictures
  for (const GlyphBlock& block : facts.blocks) {
    for (const FontGlyph& each : block.glyphs) {
      if (each.code == FontGlyph::kNone || !QChar::isPrint(each.code) || QChar::isSpace(each.code)) continue;
      const QString text = QString::fromUcs4(&each.code, 1);
      if (QChar::isLetter(each.code) && letters.size() < most) letters += text;
      QString& other = each.code < 0x80 ? plain : anything;
      if (other.size() < most) other += text;
      if (letters.size() >= most) return letters;
    }
  }
  if (letters.size() > 1) return letters;
  return anything.size() > 1 ? anything : plain;
}

void readVariations(FT_Face face, FontFacts& facts) {
  FT_MM_Var* found = nullptr;
  if (!FT_HAS_MULTIPLE_MASTERS(face) || FT_Get_MM_Var(face, &found) != 0) return;
  const std::unique_ptr<FT_MM_Var, FreeVariations> variations(found, {.library = face->glyph->library});
  constexpr double kFixed = 65'536;
  for (const FT_Var_Axis& axis : std::span(found->axis, found->num_axis)) {
    facts.axes.push_back({.name = QString::fromUtf8(axis.name),
                          .least = static_cast<double>(axis.minimum) / kFixed,
                          .usual = static_cast<double>(axis.def) / kFixed,
                          .most = static_cast<double>(axis.maximum) / kFixed});
  }
  for (const FT_Var_Named_Style& style : std::span(found->namedstyle, found->num_namedstyles)) {
    FontInstance instance{.name = nameOf(face, style.strid), .axes = {}};
    for (const FT_Fixed place : std::span(style.coords, found->num_axis))
      instance.axes.push_back(static_cast<double>(place) / kFixed);
    if (!instance.name.isEmpty()) facts.instances.push_back(std::move(instance));
  }
}

}  // namespace

FontFacts FontFacts::read(const FontFace& font) {
  FT_Face face = font.handle();
  FontFacts facts;
  const auto first = [&](std::initializer_list<unsigned> ids) {
    for (const unsigned id : ids) {
      if (const QString text = nameOf(face, id); !text.isEmpty()) return text;
    }
    return QString();
  };
  facts.family = first({TT_NAME_ID_TYPOGRAPHIC_FAMILY, TT_NAME_ID_FONT_FAMILY});
  if (facts.family.isEmpty()) facts.family = QString::fromUtf8(face->family_name);
  facts.style = first({TT_NAME_ID_TYPOGRAPHIC_SUBFAMILY, TT_NAME_ID_FONT_SUBFAMILY});
  if (facts.style.isEmpty()) facts.style = QString::fromUtf8(face->style_name);
  facts.version = first({TT_NAME_ID_VERSION_STRING});
  facts.designer = first({TT_NAME_ID_DESIGNER, TT_NAME_ID_MANUFACTURER});
  facts.license = first({TT_NAME_ID_LICENSE, TT_NAME_ID_LICENSE_URL});
  facts.copyright = first({TT_NAME_ID_COPYRIGHT});
  facts.format = QString::fromLatin1(FT_Get_Font_Format(face));
  if (facts.format == u"CFF"_s) facts.format = u"OpenType (CFF)"_s;
  facts.glyphs = face->num_glyphs;
  readGlyphs(face, facts);
  readVariations(face, facts);
  facts.letters = canWrite(face, u"Ag"_s) ? u"Ag"_s : firstLetters(facts, 2);
  facts.sample = canWrite(face, kPangram) ? kPangram : first({TT_NAME_ID_SAMPLE_TEXT});
  if (facts.sample.isEmpty()) facts.sample = firstLetters(facts, kMostSampled);
  return facts;
}

QStringList FontFacts::faceNames(const QByteArray& data) {
  QStringList names;
  for (int i = 0, count = 1; i < count; ++i) {
    const auto font = FontFace::open(data, i);
    if (!font) break;
    FT_Face face = (*font)->handle();
    count = static_cast<int>(face->num_faces);
    const QString full = nameOf(face, TT_NAME_ID_FULL_NAME);
    names << (full.isEmpty() ? QString::fromUtf8(face->family_name) : full);
  }
  return names;
}

QString characterName(char32_t code) {
  std::array<char, 128> name{};
  UErrorCode problem = U_ZERO_ERROR;
  u_charName(static_cast<UChar32>(code), U_EXTENDED_CHAR_NAME, name.data(), static_cast<int>(name.size()),
             &problem);
  return U_SUCCESS(problem) ? QString::fromLatin1(name.data()) : QString();
}

}  // namespace peek
