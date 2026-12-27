#include "viewers/pdf/MuPdf.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <thread>

#include "mupdf/fitz.h"
#include "mupdf/pdf.h"

// MuPDF reports errors with longjmp(), which skips destructors. So between fz_try and fz_catch there are only
// plain C values, and everything that needs a destructor lives outside of the small functions that have one.

namespace peek {
namespace {

constexpr std::size_t kStore = std::size_t{256} * 1024 * 1024;  // decoded pictures and fonts
constexpr std::size_t kKeptPages = 40;
constexpr std::size_t kKeptBlocks = 6;
constexpr int kBlockSize = 2048;      // pixels
constexpr double kPhoto = 1'000'000;  // pixels of a picture that is worth a block
constexpr QSizeF kSheet(595, 842);

std::atomic<int> openFiles = 0;

std::array<std::mutex, FZ_LOCK_MAX>& mutexes() {
  static std::array<std::mutex, FZ_LOCK_MAX> all;
  return all;
}

fz_context* makeContext() {
  static const fz_locks_context kLocks = {
      .user = nullptr,
      .lock = [](void*, int which) { mutexes()[static_cast<std::size_t>(which)].lock(); },
      .unlock = [](void*, int which) { mutexes()[static_cast<std::size_t>(which)].unlock(); }};
  fz_context* context = fz_new_context(nullptr, &kLocks, kStore);
  if (context == nullptr) qFatal("Not enough memory for MuPDF");
  const auto quiet = [](void*, const char*) {};
  fz_set_warning_callback(context, quiet, nullptr);
  fz_set_error_callback(context, quiet, nullptr);
  fz_try(context) {
    fz_register_document_handlers(context);
  }
  fz_catch(context) {
    qWarning("MuPDF: %s", fz_caught_message(context));
  }
  return context;
}

// Every thread has a context of its own; they share the store.
fz_context* threadContext() {
  static fz_context* const kBase = makeContext();

  struct Clone {
    fz_context* context = fz_clone_context(kBase);

    Clone() = default;

    ~Clone() { fz_drop_context(context); }
    Q_DISABLE_COPY_MOVE(Clone)
  };

  thread_local const Clone clone;
  return clone.context;
}

Error caught(fz_context* context) {
  const int code = fz_caught(context);
  Error error{.kind = Error::Kind::kBroken, .detail = QString::fromUtf8(fz_caught_message(context))};
  if (code == FZ_ERROR_UNSUPPORTED) error.kind = Error::Kind::kUnsupported;
  return error;
}

fz_document* openDocument(fz_context* context, const char* path) {
  fz_document* document = nullptr;
  fz_try(context) {
    document = fz_open_document(context, path);
  }
  fz_catch(context) {
    return nullptr;
  }
  return document;
}

// -1 if that fails, -2 if there is a password.
int countPages(fz_context* context, fz_document* document) {
  int count = -1;
  fz_try(context) {
    // Many files are encrypted with an empty password, which works by itself.
    count = fz_needs_password(context, document) != 0 && fz_authenticate_password(context, document, "") == 0
                ? -2
                : fz_count_pages(context, document);
  }
  fz_catch(context) {
    return -1;
  }
  return count;
}

bool boundPage(fz_context* context, fz_document* document, int number, fz_rect* bounds) {
  fz_page* page = nullptr;
  bool isGood = true;
  fz_var(page);
  fz_try(context) {
    // Much faster than loading the page with everything on it.
    if (pdf_document* pdf = pdf_specifics(context, document); pdf != nullptr) {
      fz_matrix matrix;
      pdf_page_obj_transform(context, pdf_lookup_page_obj(context, pdf, number), bounds, &matrix);
      *bounds = fz_transform_rect(*bounds, matrix);
    } else {
      page = fz_load_page(context, document, number);
      *bounds = fz_bound_page(context, page);
    }
  }
  fz_always(context) {
    fz_drop_page(context, page);
  }
  fz_catch(context) {
    isGood = false;
  }
  return isGood;
}

struct LoadedPage {
  fz_display_list* list;
  fz_link* links;
  fz_rect bounds;
};

bool loadPage(fz_context* context, fz_document* document, int number, LoadedPage* loaded) {
  fz_page* page = nullptr;
  bool isGood = true;
  fz_var(page);
  fz_try(context) {
    page = fz_load_page(context, document, number);
    loaded->bounds = fz_bound_page(context, page);
    loaded->list = fz_new_display_list_from_page(context, page);
  }
  fz_always(context) {
    if (loaded->list == nullptr) fz_drop_page(context, page);
  }
  fz_catch(context) {
    return false;
  }
  // Broken links are no reason to show no page.
  fz_try(context) {
    loaded->links = fz_load_links(context, page);
  }
  fz_always(context) {
    fz_drop_page(context, page);
  }
  fz_catch(context) {
    isGood = true;
  }
  return isGood;
}

// Where a link leads to: the number of a page, or -1.
int resolve(fz_context* context, fz_document* document, const char* uri, float* top) {
  int page = -1;
  fz_try(context) {
    if (fz_is_external_link(context, uri) == 0) {
      const fz_link_dest target = fz_resolve_link_dest(context, document, uri);
      page = fz_page_number_from_location(context, document, target.loc);
      *top = std::isfinite(target.y) ? target.y : 0;
    }
  }
  fz_catch(context) {
    return -1;
  }
  return page;
}

bool drawPiece(fz_context* context, fz_display_list* list, fz_matrix matrix, fz_irect area,
               unsigned char* samples, fz_cookie* cookie) {
  fz_pixmap* pixmap = nullptr;
  fz_device* device = nullptr;
  bool isGood = true;
  fz_var(pixmap);
  fz_var(device);
  fz_try(context) {
    pixmap = fz_new_pixmap_with_bbox_and_data(context, fz_device_bgr(context), area, nullptr, 1, samples);
    fz_clear_pixmap_with_value(context, pixmap, 0xff);
    device = fz_new_draw_device(context, fz_identity, pixmap);
    fz_run_display_list(context, list, device, matrix, fz_rect_from_irect(area), cookie);
    fz_close_device(context, device);
  }
  fz_always(context) {
    fz_drop_device(context, device);
    fz_drop_pixmap(context, pixmap);
  }
  fz_catch(context) {
    isGood = false;
  }
  return isGood;
}

// Finds out how large the pictures on a page are.
struct PictureFinder {
  fz_device device;
  double largest;
};

double largestPicture(fz_context* ctx, fz_display_list* list) {
  PictureFinder* finder = nullptr;
  double largest = 0;
  fz_var(finder);
  fz_try(ctx) {
    finder = fz_new_derived_device(ctx, PictureFinder);
    finder->device.fill_image = [](fz_context*, fz_device* device, fz_image* image, fz_matrix, float,
                                   fz_color_params) {
      const double pixels = static_cast<double>(image->w) * image->h;
      auto* self = reinterpret_cast<PictureFinder*>(device);
      self->largest = std::max(self->largest, pixels);
    };
    fz_run_display_list(ctx, list, &finder->device, fz_identity, fz_infinite_rect, nullptr);
    fz_close_device(ctx, &finder->device);
    largest = finder->largest;
  }
  fz_always(ctx) {
    fz_drop_device(ctx, finder == nullptr ? nullptr : &finder->device);
  }
  fz_catch(ctx) {
    return 0;
  }
  return largest;
}

fz_stext_page* readText(fz_context* context, fz_display_list* list) {
  fz_stext_page* text = nullptr;
  fz_stext_options options{};
  options.flags = FZ_STEXT_PRESERVE_IMAGES;
  fz_try(context) {
    text = fz_new_stext_page_from_display_list(context, list, &options);
  }
  fz_catch(context) {
    return nullptr;
  }
  return text;
}

QRectF fromFz(fz_rect rect) {
  const auto wide = [](float value) { return static_cast<double>(value); };
  return {QPointF(wide(rect.x0), wide(rect.y0)), QPointF(wide(rect.x1), wide(rect.y1))};
}

}  // namespace

class MuPdf::Turn {
 public:
  explicit Turn(MuPdf& file) : file_(file) {
    ++file.waiting_;
    file.documentMutex_.lock();
    --file.waiting_;
  }

  ~Turn() { file_.documentMutex_.unlock(); }

  Q_DISABLE_COPY_MOVE(Turn)

  static void waitForOthers(const MuPdf& file) {
    while (file.waiting_ > 0)
      std::this_thread::sleep_for(std::chrono::microseconds(200));
  }

 private:
  MuPdf& file_;
};

Result<std::shared_ptr<MuPdf>> MuPdf::open(const QByteArray& path) {
  fz_context* context = threadContext();
  fz_document* document = openDocument(context, path.constData());
  if (document == nullptr) return std::unexpected(caught(context));
  std::shared_ptr<MuPdf> file(new MuPdf(document));
  file->pageCount_ = countPages(context, document);
  if (file->pageCount_ == -2) return std::unexpected(Error{.kind = Error::Kind::kEncrypted, .detail = {}});
  if (file->pageCount_ < 0) return std::unexpected(caught(context));
  if (file->pageCount_ == 0)
    return std::unexpected(Error{.kind = Error::Kind::kBroken, .detail = QStringLiteral("It has no pages.")});
  return file;
}

MuPdf::MuPdf(fz_document* document) : document_(document) {
  ++openFiles;
}

MuPdf::~MuPdf() {
  pages_.clear();
  fz_context* context = threadContext();
  fz_drop_document(context, document_);
  // The store keeps decoded pictures and fonts until it is full.
  if (--openFiles == 0) {
    fz_empty_store(context);
    fz_purge_glyph_cache(context);
  }
}

QSizeF MuPdf::pageSize(int page) {
  Turn::waitForOthers(*this);
  fz_rect bounds{};
  {
    const Turn turn(*this);
    if (!boundPage(threadContext(), document_, page, &bounds)) return kSheet;
  }
  const QSizeF size = fromFz(bounds).size();
  return size.width() >= 1 && size.height() >= 1 ? size : kSheet;
}

MuPdf::Page MuPdf::page(int number) {
  const auto known = [&]() -> Page {
    const std::scoped_lock lock(cacheMutex_);
    const auto found = std::ranges::find(pages_, number, [](const auto& each) { return each.first; });
    if (found == pages_.end()) return {};
    pages_.splice(pages_.begin(), pages_, found);
    return pages_.front().second;
  };
  if (Page page = known(); page.list) return page;
  const Turn turn(*this);
  // Another thread may have loaded it in the meantime.
  if (Page page = known(); page.list) return page;

  fz_context* context = threadContext();
  LoadedPage loaded{};
  if (!loadPage(context, document_, number, &loaded)) return {};
  Page page{.list = std::shared_ptr<fz_display_list>(
                loaded.list, [](fz_display_list* list) { fz_drop_display_list(threadContext(), list); }),
            .corner = fromFz(loaded.bounds).topLeft(),
            .hasPhotos = largestPicture(context, loaded.list) >= kPhoto};
  auto links = std::make_shared<std::vector<PageLink>>();
  for (const fz_link* link = loaded.links; link != nullptr; link = link->next) {
    float top = 0;
    const int target = resolve(context, document_, link->uri, &top);
    links->push_back({.area = fromFz(link->rect).translated(-page.corner),
                      .page = target,
                      .top = static_cast<double>(top),
                      .uri = target < 0 ? QString::fromUtf8(link->uri) : QString()});
  }
  fz_drop_link(context, loaded.links);

  const std::scoped_lock lock(cacheMutex_);
  links_[number] = std::move(links);
  pages_.emplace_front(number, page);
  if (pages_.size() > kKeptPages) pages_.pop_back();
  return page;
}

QImage MuPdf::draw(const Page& page, double scale, QRect pixels, const std::stop_token& stop) {
  QImage image(pixels.size(), QImage::Format_RGB32);
  if (image.isNull()) return {};
  const auto factor = static_cast<float>(scale);
  const fz_matrix matrix =
      fz_concat(fz_translate(static_cast<float>(-page.corner.x()), static_cast<float>(-page.corner.y())),
                fz_scale(factor, factor));
  const fz_irect area{
      .x0 = pixels.left(), .y0 = pixels.top(), .x1 = pixels.right() + 1, .y1 = pixels.bottom() + 1};
  fz_cookie cookie{};
  const std::stop_callback abort(stop, [&cookie] { cookie.abort = 1; });
  drawPiece(threadContext(), page.list.get(), matrix, area, image.bits(), &cookie);
  return image;
}

QImage MuPdf::render(int number, double scale, QRect pixels, const std::stop_token& stop) {
  if (stop.stop_requested()) return {};
  const Page page = this->page(number);
  if (!page.list || stop.stop_requested()) return {};
  // MuPDF decodes a photo again for every piece of it, so drawing many pieces takes longer than all at once.
  if (page.hasPhotos) return cutFromBlock(number, page, scale, pixels, stop);
  return draw(page, scale, pixels, stop);
}

QImage MuPdf::cutFromBlock(int number, const Page& page, double scale, QRect pixels,
                           const std::stop_token& stop) {
  const auto from = [](int pixel) { return pixel / kBlockSize * kBlockSize; };
  // Tiles have a border of one pixel, which must not lead to another block.
  const QPoint middle = pixels.center();
  QRect wanted = QRect(from(middle.x()), from(middle.y()), kBlockSize, kBlockSize).adjusted(-1, -1, 1, 1);
  if (!wanted.contains(pixels)) wanted = pixels;
  const std::shared_ptr<Block> block = this->block(number, scale, wanted);
  // The first one draws it, the others wait.
  while (!block->mutex.try_lock_for(std::chrono::milliseconds(10))) {
    if (stop.stop_requested()) return {};
  }
  const std::unique_lock lock(block->mutex, std::adopt_lock);
  if (block->image.isNull()) {
    QImage image = draw(page, scale, wanted, stop);
    if (stop.stop_requested()) return {};
    block->image = std::move(image);
  }
  return block->image.copy(pixels.translated(-wanted.topLeft()));
}

std::shared_ptr<MuPdf::Block> MuPdf::block(int page, double scale, QRect pixels) {
  const std::scoped_lock lock(cacheMutex_);
  const auto found = std::ranges::find_if(blocks_, [&](const auto& each) {
    return each->page == page && each->scale == scale && each->pixels == pixels;
  });
  if (found != blocks_.end()) {
    blocks_.splice(blocks_.begin(), blocks_, found);
    return blocks_.front();
  }
  auto block = std::make_shared<Block>();
  block->page = page;
  block->scale = scale;
  block->pixels = pixels;
  blocks_.push_front(block);
  if (blocks_.size() > kKeptBlocks) blocks_.pop_back();
  return block;
}

std::vector<QRectF> MuPdf::blocks(int number) {
  const Page page = this->page(number);
  if (!page.list) return {};
  fz_context* context = threadContext();
  fz_stext_page* text = readText(context, page.list.get());
  if (text == nullptr) return {};
  std::vector<QRectF> blocks;
  for (const fz_stext_block* block = text->first_block; block != nullptr; block = block->next) {
    const QRectF area = fromFz(block->bbox).translated(-page.corner);
    if (area.width() > 1 && area.height() > 1) blocks.push_back(area);
  }
  fz_drop_stext_page(context, text);
  return blocks;
}

std::shared_ptr<const std::vector<PageLink>> MuPdf::links(int page) const {
  const std::scoped_lock lock(cacheMutex_);
  const auto found = links_.find(page);
  return found == links_.end() ? nullptr : found->second;
}

void MuPdf::forgetPages() {
  std::list<std::pair<int, Page>> pages;
  std::list<std::shared_ptr<Block>> blocks;
  const std::scoped_lock lock(cacheMutex_);
  pages.swap(pages_);
  blocks.swap(blocks_);
}

}  // namespace peek
