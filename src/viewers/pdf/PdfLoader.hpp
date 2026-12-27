#pragma once

#include <QByteArray>
#include <functional>
#include <map>
#include <memory>
#include <stop_token>
#include <vector>

#include "core/Error.hpp"
#include "viewers/pdf/MuPdf.hpp"
#include "viewers/pdf/PagePlace.hpp"
#include "viewers/pdf/PdfSource.hpp"

namespace peek {

struct PdfRequest {
  QByteArray path;
  PagePlace place;
  // For a preload, the pages that are seen first are drawn in the resolution of the screen, with `sheetWidth`
  // pixels for the width of a page and `viewHeight` pixels to fill. Otherwise only the first one is, and
  // small: the window goes on from there.
  bool isPreload = false;
  double sheetWidth = 0;
  double viewHeight = 0;
  double unit = 1;  // pixels per point at 100 %
};

// What is known so far. Every step has all of the one before.
struct PdfStep {
  std::shared_ptr<MuPdf> file;
  std::vector<QSizeF> sizes;  // of all pages; guessed as long as nobody has looked
  std::map<int, PdfSource::Overview> overviews;
};

// Opens a document as far as the first screen needs it.
Result<PdfStep> loadPdf(const PdfRequest& request, const std::stop_token& stop,
                        const std::function<void(PdfStep)>& publish);

// Draws the pages that are seen from a place on.
std::map<int, PdfSource::Overview> drawFirstPages(MuPdf& file, const std::vector<QSizeF>& sizes,
                                                  const PdfRequest& request, const std::stop_token& stop);

// The real sizes of all pages. Hands them on now and then, because long documents take a while.
std::vector<QSizeF> measurePages(MuPdf& file, std::vector<QSizeF> sizes, const std::stop_token& stop,
                                 const std::function<void(const std::vector<QSizeF>&)>& publish);

}  // namespace peek
