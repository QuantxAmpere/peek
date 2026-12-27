#include "viewers/pdf/PdfLoader.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace peek {
namespace {

using std::chrono_literals::operator""ms;

constexpr int kMeasuredFirst = 20;
constexpr auto kPublishEvery = 200ms;
constexpr double kMostPixels = 12e6;  // for one page

}  // namespace

std::map<int, PdfSource::Overview> drawFirstPages(MuPdf& file, const std::vector<QSizeF>& sizes,
                                                  const PdfRequest& request, const std::stop_token& stop) {
  std::map<int, PdfSource::Overview> overviews;
  const PageLayout layout(sizes);
  const int first = std::clamp(request.place.page, 0, layout.count() - 1);
  const double fitting = request.sheetWidth / layout.size(first).width();
  const double shown = request.place.zoom > 0 ? request.place.zoom * request.unit : fitting;
  // The upper part of the page may be above the window.
  double bottom = -std::max(0.0, request.place.offset) * layout.size(first).height() * shown;
  for (int page = first; page < layout.count() && bottom < request.viewHeight; ++page) {
    if (stop.stop_requested()) break;
    const QSizeF size = layout.size(page);
    bottom += (size.height() + PageLayout::kGap) * shown;
    const bool isLarge = size.width() * size.height() * shown * shown > kMostPixels;
    const double scale =
        request.isPreload && !isLarge ? shown : PdfSource(nullptr, layout, {}).previewScale(page);
    const QRect whole(0, 0, static_cast<int>(std::ceil(size.width() * scale)),
                      static_cast<int>(std::ceil(size.height() * scale)));
    QImage image = file.render(page, scale, whole, stop);
    if (!image.isNull()) overviews[page] = {.image = std::move(image), .scale = scale};
    if (!request.isPreload) break;
  }
  return overviews;
}

Result<PdfStep> loadPdf(const PdfRequest& request, const std::stop_token& stop,
                        const std::function<void(PdfStep)>& publish) {
  auto file = MuPdf::open(request.path);
  if (!file) return std::unexpected(file.error());
  PdfStep step{.file = *file, .sizes = {}, .overviews = {}};
  const int count = step.file->pageCount();
  step.sizes.assign(static_cast<std::size_t>(count), step.file->pageSize(0));
  const int seen = std::clamp(request.place.page, 0, count - 1);
  for (int page = 0; page < count; ++page) {
    if (page >= kMeasuredFirst && std::abs(page - seen) > kMeasuredFirst / 2) continue;
    if (stop.stop_requested()) return step;
    step.sizes[static_cast<std::size_t>(page)] = step.file->pageSize(page);
  }
  publish(step);
  step.overviews = drawFirstPages(*step.file, step.sizes, request, stop);
  return step;
}

std::vector<QSizeF> measurePages(MuPdf& file, std::vector<QSizeF> sizes, const std::stop_token& stop,
                                 const std::function<void(const std::vector<QSizeF>&)>& publish) {
  auto last = std::chrono::steady_clock::now();
  for (std::size_t page = 0; page < sizes.size() && !stop.stop_requested(); ++page) {
    sizes[page] = file.pageSize(static_cast<int>(page));
    if (std::chrono::steady_clock::now() - last < kPublishEvery) continue;
    publish(sizes);
    last = std::chrono::steady_clock::now();
  }
  return sizes;
}

}  // namespace peek
