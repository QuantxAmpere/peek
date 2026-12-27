#pragma once

#include <QString>
#include <QStringList>
#include <cstdint>
#include <vector>

#include "viewers/font/FontFace.hpp"

namespace peek {

// Something that a variable font can be changed in.
struct FontAxis {
  QString name;
  double least = 0;
  double usual = 0;
  double most = 0;
};

// A look of a variable font that has a name.
struct FontInstance {
  QString name;
  std::vector<double> axes;
};

struct FontGlyph {
  static constexpr char32_t kNone = 0xffffffff;

  char32_t code = kNone;  // the character that it stands for
  std::uint32_t glyph = 0;
};

// Glyphs that belong together, by the blocks of Unicode.
struct GlyphBlock {
  QString name;
  std::vector<FontGlyph> glyphs;
};

// What a font says about itself.
struct FontFacts {
  QString family;
  QString style;
  QString version;
  QString designer;
  QString license;
  QString copyright;
  QString format;   // "TrueType"
  QString letters;  // two that show what it looks like
  QString sample;   // a sentence that it can write
  qint64 glyphs = 0;
  qint64 characters = 0;
  std::vector<FontAxis> axes;
  std::vector<FontInstance> instances;
  std::vector<GlyphBlock> blocks;

  static FontFacts read(const FontFace& font);
  // The names of all fonts in a file.
  static QStringList faceNames(const QByteArray& data);
};

QString characterName(char32_t code);  // "LATIN SMALL LETTER A"

}  // namespace peek
