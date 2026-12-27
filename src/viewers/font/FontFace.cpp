#include "viewers/font/FontFace.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include FT_OUTLINE_H
#include <hb-ft.h>
#include <hb.h>
#include <QPainter>
#include <algorithm>
#include <array>
#include <cmath>

namespace peek {
namespace {

constexpr double kLine = 1.5;       // height of a picture in sizes of the font
constexpr double kBaseline = 1.08;  // where the text stands in it
constexpr double kMargin = 0.06;    // on the left, for what reaches out
constexpr double kInCell = 0.72;    // where a glyph stands in its cell
constexpr double kUnits = 64;       // FreeType and HarfBuzz count in 64th of a pixel

struct FreeBuffer {
  void operator()(hb_buffer_t* buffer) const { hb_buffer_destroy(buffer); }
};

// Puts a picture of how much of each pixel is covered into the image.
void blend(const FT_Bitmap& bitmap, int left, int top, const QColor& color, QImage& into) {
  const int opacity = color.alpha();
  const auto rows = static_cast<int>(bitmap.rows);
  const auto width = static_cast<int>(bitmap.width);
  for (int row = std::max(0, -top); row < rows && top + row < into.height(); ++row) {
    const unsigned char* from = bitmap.buffer + (static_cast<std::ptrdiff_t>(row) * bitmap.pitch);
    auto* to = reinterpret_cast<QRgb*>(into.scanLine(top + row));
    for (int x = std::max(0, -left); x < width && left + x < into.width(); ++x) {
      int covered = from[x];
      if (bitmap.pixel_mode == FT_PIXEL_MODE_MONO)
        covered = (from[x / 8] & (0x80U >> static_cast<unsigned>(x % 8))) != 0 ? 255 : 0;
      if (covered == 0) continue;
      const int alpha = covered * opacity / 255;
      const QRgb below = to[left + x];
      const auto mix = [&](int above, int under) {
        return ((above * alpha) + (under * (255 - alpha))) / 255;
      };
      to[left + x] = qRgba(mix(color.red(), qRed(below)), mix(color.green(), qGreen(below)),
                           mix(color.blue(), qBlue(below)), alpha + (qAlpha(below) * (255 - alpha) / 255));
    }
  }
}

QImage emptyImage(int width, int height) {
  QImage image(std::max(1, width), std::max(1, height), QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  return image;
}

QPainterPath pathOf(FT_Outline& outline, double x, double y) {
  struct State {
    QPainterPath path;
    double x;
    double y;

    QPointF at(const FT_Vector* point) const {
      return {x + (static_cast<double>(point->x) / kUnits), y - (static_cast<double>(point->y) / kUnits)};
    }
  };

  State state{.path = {}, .x = x, .y = y};
  FT_Outline_Funcs functions{};
  functions.move_to = [](const FT_Vector* to, void* user) {
    auto* now = static_cast<State*>(user);
    now->path.closeSubpath();
    now->path.moveTo(now->at(to));
    return 0;
  };
  functions.line_to = [](const FT_Vector* to, void* user) {
    auto* now = static_cast<State*>(user);
    now->path.lineTo(now->at(to));
    return 0;
  };
  functions.conic_to = [](const FT_Vector* control, const FT_Vector* to, void* user) {
    auto* now = static_cast<State*>(user);
    now->path.quadTo(now->at(control), now->at(to));
    return 0;
  };
  functions.cubic_to = [](const FT_Vector* first, const FT_Vector* second, const FT_Vector* to, void* user) {
    auto* now = static_cast<State*>(user);
    now->path.cubicTo(now->at(first), now->at(second), now->at(to));
    return 0;
  };
  FT_Outline_Decompose(&outline, &functions, &state);
  state.path.closeSubpath();
  return state.path;
}

}  // namespace

void FontFace::FreeLibrary::operator()(FT_LibraryRec_* library) const {
  FT_Done_FreeType(library);
}

void FontFace::FreeFace::operator()(FT_FaceRec_* face) const {
  FT_Done_Face(face);
}

void FontFace::FreeFont::operator()(hb_font_t* font) const {
  hb_font_destroy(font);
}

Result<std::shared_ptr<FontFace>> FontFace::open(QByteArray data, int index) {
  std::shared_ptr<FontFace> font(new FontFace);
  font->data_ = std::move(data);
  FT_Library library = nullptr;
  if (FT_Init_FreeType(&library) != 0)
    return std::unexpected(
        Error{.kind = Error::Kind::kInternal, .detail = QStringLiteral("FreeType does not start.")});
  font->library_.reset(library);
  FT_Face face = nullptr;
  const FT_Error code = FT_New_Memory_Face(library, reinterpret_cast<const FT_Byte*>(font->data_.constData()),
                                           font->data_.size(), index, &face);
  if (code != 0) {
    const char* text = FT_Error_String(code);
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = QString::fromLatin1(text)});
  }
  font->face_.reset(face);
  font->font_.reset(hb_ft_font_create(face, nullptr));
  hb_ft_font_set_load_flags(font->font_.get(), FT_LOAD_NO_HINTING | FT_LOAD_COLOR);
  return font;
}

int FontFace::heightFor(double pixels) {
  return static_cast<int>(std::ceil(pixels * kLine));
}

double FontFace::prepare(double pixels, const std::vector<double>& axes) {
  double scale = 1;
  if (FT_IS_SCALABLE(face_.get()) || face_->num_fixed_sizes == 0) {
    FT_Set_Char_Size(face_.get(), 0, static_cast<FT_F26Dot6>(std::lround(pixels * kUnits)), 0, 0);
  } else {
    // The smallest that is large enough, else the largest.
    const std::span sizes(face_->available_sizes, static_cast<std::size_t>(face_->num_fixed_sizes));
    std::size_t best = 0;
    for (std::size_t i = 1; i < sizes.size(); ++i) {
      const auto now = static_cast<double>(sizes[best].y_ppem) / kUnits;
      const auto each = static_cast<double>(sizes[i].y_ppem) / kUnits;
      if (now < pixels ? each > now : each >= pixels && each < now) best = i;
    }
    FT_Select_Size(face_.get(), static_cast<FT_Int>(best));
    scale = pixels * kUnits / std::max(1.0, static_cast<double>(sizes[best].y_ppem));
  }
  if (FT_HAS_MULTIPLE_MASTERS(face_.get())) {
    std::vector<FT_Fixed> places;
    places.reserve(axes.size());
    for (const double each : axes)
      places.push_back(static_cast<FT_Fixed>(std::lround(each * 65'536)));
    FT_Set_Var_Design_Coordinates(face_.get(), static_cast<FT_UInt>(places.size()), places.data());
  }
  hb_ft_font_changed(font_.get());
  return scale;
}

std::vector<FontFace::Placed> FontFace::place(const FontWish& wish, double scale) const {
  double x = wish.pixels * kMargin;
  const double y = wish.pixels * kBaseline;
  if (wish.glyph) return {{.glyph = *wish.glyph, .x = x, .y = y}};
  const std::unique_ptr<hb_buffer_t, FreeBuffer> buffer(hb_buffer_create());
  hb_buffer_add_utf16(buffer.get(), wish.text.utf16(), static_cast<int>(wish.text.size()), 0, -1);
  hb_buffer_guess_segment_properties(buffer.get());
  hb_shape(font_.get(), buffer.get(), nullptr, 0);
  unsigned count = 0;
  const hb_glyph_info_t* infos = hb_buffer_get_glyph_infos(buffer.get(), &count);
  const hb_glyph_position_t* positions = hb_buffer_get_glyph_positions(buffer.get(), &count);
  std::vector<Placed> all;
  all.reserve(count);
  for (unsigned i = 0; i < count && x < wish.width; ++i) {
    all.push_back({.glyph = infos[i].codepoint,
                   .x = x + (positions[i].x_offset / kUnits * scale),
                   .y = y - (positions[i].y_offset / kUnits * scale)});
    x += positions[i].x_advance / kUnits * scale;
  }
  return all;
}

void FontFace::paint(const Placed& glyph, double scale, const QColor& color, QImage& into) {
  if (FT_Load_Glyph(face_.get(), glyph.glyph, FT_LOAD_NO_HINTING | FT_LOAD_COLOR) != 0) return;
  FT_GlyphSlot slot = face_->glyph;
  const double whole = std::floor(glyph.x);
  const double line = std::round(glyph.y);
  if (slot->format == FT_GLYPH_FORMAT_OUTLINE)
    FT_Outline_Translate(&slot->outline, static_cast<FT_Pos>(std::lround((glyph.x - whole) * kUnits)), 0);
  if (slot->format != FT_GLYPH_FORMAT_BITMAP && FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL) != 0) return;
  const FT_Bitmap& bitmap = slot->bitmap;
  if (bitmap.buffer == nullptr) return;
  if (bitmap.pixel_mode == FT_PIXEL_MODE_BGRA) {
    const QImage picture(bitmap.buffer, static_cast<int>(bitmap.width), static_cast<int>(bitmap.rows),
                         bitmap.pitch, QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&into);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(QRectF(glyph.x + (slot->bitmap_left * scale), glyph.y - (slot->bitmap_top * scale),
                             picture.width() * scale, picture.height() * scale),
                      picture);
    return;
  }
  blend(bitmap, static_cast<int>(whole) + slot->bitmap_left, static_cast<int>(line) - slot->bitmap_top, color,
        into);
}

QImage FontFace::draw(const FontWish& wish) {
  const std::scoped_lock lock(mutex_);
  const double scale = prepare(wish.pixels, wish.axes);
  QImage image = emptyImage(wish.width, heightFor(wish.pixels));
  for (const Placed& each : place(wish, scale))
    paint(each, scale, wish.color, image);
  return image;
}

QPainterPath FontFace::outline(const FontWish& wish) {
  const std::scoped_lock lock(mutex_);
  const double scale = prepare(wish.pixels, wish.axes);
  QPainterPath path;
  if (!FT_IS_SCALABLE(face_.get())) return path;
  for (const Placed& each : place(wish, scale)) {
    if (FT_Load_Glyph(face_.get(), each.glyph, FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP) != 0) continue;
    if (face_->glyph->format == FT_GLYPH_FORMAT_OUTLINE)
      path.addPath(pathOf(face_->glyph->outline, each.x, std::round(each.y)));
  }
  return path;
}

QImage FontFace::drawCells(std::span<const std::uint32_t> glyphs, int cell, const FontWish& wish) {
  const std::scoped_lock lock(mutex_);
  const double scale = prepare(wish.pixels, wish.axes);
  QImage image = emptyImage(cell * static_cast<int>(glyphs.size()), cell);
  double left = 0;
  for (const std::uint32_t glyph : glyphs) {
    double advance = 0;
    if (FT_Load_Glyph(face_.get(), glyph, FT_LOAD_NO_HINTING | FT_LOAD_COLOR) == 0)
      advance = static_cast<double>(face_->glyph->advance.x) / kUnits * scale;
    // Marks that sit on other letters have no width of their own.
    paint({.glyph = glyph, .x = left + ((cell - advance) / 2), .y = cell * kInCell}, scale, wish.color,
          image);
    left += cell;
  }
  return image;
}

QString FontFace::glyphName(std::uint32_t glyph) {
  const std::scoped_lock lock(mutex_);
  if (!FT_HAS_GLYPH_NAMES(face_.get())) return {};
  std::array<char, 128> name{};
  if (FT_Get_Glyph_Name(face_.get(), glyph, name.data(), name.size()) != 0) return {};
  return QString::fromLatin1(name.data());
}

}  // namespace peek
