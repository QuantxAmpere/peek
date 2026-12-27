#include "viewers/pdf/PdfSource.hpp"

#include <cmath>

namespace peek {

double PdfSource::previewScale(int part) const {
  constexpr double kPixels = 150'000;  // about a third of the resolution of the screen
  const QSizeF size = layout_.size(part);
  return std::sqrt(kPixels / (size.width() * size.height()));
}

}  // namespace peek
