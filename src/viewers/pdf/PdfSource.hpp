#pragma once

#include <map>
#include <memory>

#include "blocks/TileSource.hpp"
#include "viewers/pdf/MuPdf.hpp"
#include "viewers/pdf/PageLayout.hpp"

namespace peek {

// The pages of a document for a TileSurface.
class PdfSource : public TileSource {
 public:
  struct Overview {
    QImage image;
    double scale = 0;
  };

  PdfSource(std::shared_ptr<MuPdf> file, PageLayout layout, std::map<int, Overview> overviews,
            bool isUnfinished = false)
      : file_(std::move(file)),
        layout_(std::move(layout)),
        overviews_(std::move(overviews)),
        isUnfinished_(isUnfinished) {}

  const PageLayout& layout() const { return layout_; }

  const std::map<int, Overview>& overviews() const { return overviews_; }

  int partCount() const override { return layout_.count(); }

  QSizeF partSize(int part) const override { return layout_.size(part); }

  QPointF partPosition(int part) const override { return layout_.position(part); }

  double sharpScale(double zoom) const override { return zoom; }

  bool isPaper() const override { return true; }

  bool isUnfinished() const override { return isUnfinished_; }

  double previewScale(int part) const override;

  QImage overview(int part) const override {
    const auto found = overviews_.find(part);
    return found == overviews_.end() ? QImage() : found->second.image;
  }

  double overviewScale(int part) const override {
    const auto found = overviews_.find(part);
    return found == overviews_.end() ? 1 : found->second.scale;
  }

  QImage render(int part, double scale, QRect pixels, const std::stop_token& stop) const override {
    return file_->render(part, scale, pixels, stop);
  }

 private:
  std::shared_ptr<MuPdf> file_;
  PageLayout layout_;
  std::map<int, Overview> overviews_;
  bool isUnfinished_;  // the first page is still being drawn
};

}  // namespace peek
