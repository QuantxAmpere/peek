#include "viewers/image/SvgSource.hpp"

#include <cairo.h>
#include <gio/gio.h>
#include <algorithm>

namespace peek {
namespace {

constexpr double kOverview = 1600;  // about the size of the window that it opens in
constexpr double kWithoutSize = 512;

struct FreeError {
  void operator()(GError* error) const { g_error_free(error); }
};

struct DestroySurface {
  void operator()(cairo_surface_t* surface) const { cairo_surface_destroy(surface); }
};

struct DestroyContext {
  void operator()(cairo_t* context) const { cairo_destroy(context); }
};

// In pixels at 100 %.
QSizeF sizeOf(RsvgHandle* handle) {
  double width = 0;
  double height = 0;
  if (rsvg_handle_get_intrinsic_size_in_pixels(handle, &width, &height) != FALSE && width > 0 && height > 0)
    return {width, height};
  gboolean hasBox = FALSE;
  RsvgRectangle box{};
  rsvg_handle_get_intrinsic_dimensions(handle, nullptr, nullptr, nullptr, nullptr, &hasBox, &box);
  if (hasBox != FALSE && box.width > 0 && box.height > 0) return {box.width, box.height};
  return {kWithoutSize, kWithoutSize};
}

}  // namespace

Result<std::shared_ptr<const SvgSource>> SvgSource::open(const QByteArray& data, const QByteArray& path) {
  std::shared_ptr<SvgSource> source(new SvgSource(data, path));
  auto handle = source->parse();
  if (!handle) return std::unexpected(handle.error());
  source->size_ = sizeOf(handle->get());
  source->handles_.push_back(*std::move(handle));
  source->overviewScale_ = kOverview / std::max(source->size_.width(), source->size_.height());
  const QSizeF pixels = source->size_ * source->overviewScale_;
  source->overview_ = source->render(0, source->overviewScale_, QRect(QPoint(), pixels.toSize()), {});
  return source;
}

Result<SvgSource::Handle> SvgSource::parse() const {
  const std::unique_ptr<GInputStream, Unref> stream(
      g_memory_input_stream_new_from_data(data_.constData(), data_.size(), nullptr));
  const std::unique_ptr<GFile, Unref> file(g_file_new_for_path(path_.constData()));
  GError* error = nullptr;
  Handle handle(rsvg_handle_new_from_stream_sync(stream.get(), file.get(), RSVG_HANDLE_FLAG_UNLIMITED,
                                                 nullptr, &error));
  if (handle) return handle;
  const std::unique_ptr<GError, FreeError> owned(error);
  return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = QString::fromUtf8(owned->message)});
}

QImage SvgSource::render(int /*part*/, double scale, QRect pixels, const std::stop_token& stop) const {
  if (stop.stop_requested()) return {};
  Handle handle;
  {
    const std::scoped_lock lock(mutex_);
    if (!handles_.empty()) {
      handle = std::move(handles_.back());
      handles_.pop_back();
    }
  }
  if (!handle) {
    auto parsed = parse();
    if (!parsed) return {};
    handle = *std::move(parsed);
  }
  QImage image(pixels.size(), QImage::Format_ARGB32_Premultiplied);
  image.fill(Qt::transparent);
  {
    const std::unique_ptr<cairo_surface_t, DestroySurface> surface(
        cairo_image_surface_create_for_data(image.bits(), CAIRO_FORMAT_ARGB32, image.width(), image.height(),
                                            static_cast<int>(image.bytesPerLine())));
    const std::unique_ptr<cairo_t, DestroyContext> context(cairo_create(surface.get()));
    cairo_translate(context.get(), -pixels.x(), -pixels.y());
    const RsvgRectangle whole{
        .x = 0, .y = 0, .width = size_.width() * scale, .height = size_.height() * scale};
    rsvg_handle_render_document(handle.get(), context.get(), &whole, nullptr);
    cairo_surface_flush(surface.get());
  }
  const std::scoped_lock lock(mutex_);
  handles_.push_back(std::move(handle));
  return image;
}

}  // namespace peek
