#pragma once

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QPainterPath>
#include <QString>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

#include "core/Error.hpp"

struct FT_LibraryRec_;
struct FT_FaceRec_;
struct FT_GlyphSlotRec_;
struct hb_font_t;

namespace peek {

// What to draw with a font.
struct FontWish {
  QString text;
  std::optional<std::uint32_t> glyph = {};  // this one instead of the text
  double pixels = 16;                       // the size
  int width = 0;                            // of the picture
  QColor color;
  std::vector<double> axes = {};  // of a variable font; empty for its usual look

  bool operator==(const FontWish&) const = default;
};

// One font out of a file, drawn by FreeType and shaped by HarfBuzz.
//
// Not by Qt: a font that is given to QFontDatabase and taken away again makes Qt forget all fonts of the
// interface, which then takes 100 ms to come back.
//
// May be used by several threads, which wait for each other.
class FontFace {
 public:
  static Result<std::shared_ptr<FontFace>> open(QByteArray data, int index);

  ~FontFace() = default;
  Q_DISABLE_COPY_MOVE(FontFace)

  // The pictures are higher than the size, so that there is room for what goes below and above the line.
  static int heightFor(double pixels);

  QImage draw(const FontWish& wish);
  // The outlines of the same text at the same place.
  QPainterPath outline(const FontWish& wish);
  // One glyph after the other, each in the middle of a square cell. `wish` says the size, the color and the
  // axes.
  QImage drawCells(std::span<const std::uint32_t> glyphs, int cell, const FontWish& wish);

  QString glyphName(std::uint32_t glyph);

  // Only for reading what the font says about itself, before anybody else has it.
  FT_FaceRec_* handle() const { return face_.get(); }

 private:
  struct FreeLibrary {
    void operator()(FT_LibraryRec_* library) const;
  };

  struct FreeFace {
    void operator()(FT_FaceRec_* face) const;
  };

  struct FreeFont {
    void operator()(hb_font_t* font) const;
  };

  struct Placed {
    std::uint32_t glyph = 0;
    double x = 0;  // of its origin
    double y = 0;
  };

  FontFace() = default;

  // The factor by which its pictures have to be enlarged: some fonts only have pictures of one size.
  double prepare(double pixels, const std::vector<double>& axes);
  std::vector<Placed> place(const FontWish& wish, double scale) const;
  void paint(const Placed& glyph, double scale, const QColor& color, QImage& into);

  std::mutex mutex_;
  QByteArray data_;  // has to live as long as the face
  std::unique_ptr<FT_LibraryRec_, FreeLibrary> library_;
  std::unique_ptr<FT_FaceRec_, FreeFace> face_;
  std::unique_ptr<hb_font_t, FreeFont> font_;
};

}  // namespace peek
