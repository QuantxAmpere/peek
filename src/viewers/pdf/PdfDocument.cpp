#include "viewers/pdf/PdfDocument.hpp"

#include <QJsonObject>
#include <chrono>

#include "core/Format.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;
using std::chrono_literals::operator""ms;

constexpr auto kSaveAfter = 500ms;

// Of the window that was seen last. The numbers are those of the first start.
struct Sheet {
  double width = 1100;
  double viewHeight = 1116;
  double unit = 96.0 / 72;
};

Sheet& lastSheet() {
  static Sheet sheet;
  return sheet;
}

PagePlace placeFrom(const QJsonObject& saved, const PagePlace& otherwise) {
  if (saved.isEmpty()) return otherwise;
  return {.page = saved.value("page"_L1).toInt(),
          .offset = saved.value("offset"_L1).toDouble(),
          .zoom = saved.value("zoom"_L1).toDouble()};
}

bool isPaged(const QMimeType& type) {
  return type.inherits(u"application/pdf"_s) || type.inherits(u"application/oxps"_s) ||
         type.inherits(u"application/vnd.ms-xpsdocument"_s) ||
         type.inherits(u"application/vnd.comicbook+zip"_s) || type.inherits(u"application/x-cbz"_s);
}

}  // namespace

const ViewerType PdfDocument::kType = {
    .name = "pdf",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Pdf/PdfView.qml"_s),
    .match =
        [](const FileInfo& info) {
          return info.isLocal() && info.isRegular() && isPaged(info.mime) ? 10 : 0;
        },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<PdfDocument>(info, context);
    },
    .preload = Preload::kAlways,
    .keys = KeyGroup::kDocument,
    .warmUp = ":/qt/qml/Peek/Viewers/Pdf/warmup.pdf",
};

PdfDocument::PdfDocument(const FileInfo& info, const Context& context)
    : PdfDocument(info, context, {.name = info.path, .firstPlace = {}, .isDraft = false}) {}

PdfDocument::PdfDocument(const FileInfo& info, const Context& context, Origin origin)
    : Document(info),
      origin_(std::move(origin)),
      jobs_(context.jobs),
      positions_(context.positions),
      tiles_(context.jobs),
      place_(placeFrom(positions_.find(origin_.name), origin_.firstPlace)),
      currentPage_(place_.page) {
  saveTimer_.setSingleShot(true);
  saveTimer_.setInterval(kSaveAfter);
  connect(&saveTimer_, &QTimer::timeout, this, &PdfDocument::savePlace);
  describe();
}

PdfDocument::~PdfDocument() {
  if (saveTimer_.isActive()) savePlace();
}

void PdfDocument::rememberSheet(double width, double viewHeight, double unit) {
  lastSheet() = {.width = width, .viewHeight = viewHeight, .unit = unit};
}

PdfRequest PdfDocument::request(bool isPreload) const {
  const Sheet& sheet = lastSheet();
  return {.path = info().path,
          .place = place_,
          .isPreload = isPreload,
          .sheetWidth = sheet.width,
          .viewHeight = sheet.viewHeight,
          .unit = sheet.unit};
}

void PdfDocument::load(JobPriority priority) {
  loading_ = jobs_.run(
      priority, this,
      [request = request(priority == JobPriority::kPreload)](
          const std::stop_token& stop, Emitter<Result<PdfStep>>& emit) -> Result<PdfStep> {
        return loadPdf(request, stop, [&emit](PdfStep step) { emit(Result<PdfStep>(std::move(step))); });
      },
      [this, priority](Result<PdfStep> step) {
        if (!step) {
          fail(step.error());
          return;
        }
        const bool isFirst = file_ == nullptr;
        take(*std::move(step));
        if (isFirst) {
          findBoxes(priority);
          return;
        }
        setStage(Stage::kReady);
        measure(priority);
      });
}

void PdfDocument::activate() {
  redrawing_.cancel();
  loading_.setPriority(JobPriority::kInteractive);
  measuring_.setPriority(JobPriority::kInteractive);
  findingBoxes_.setPriority(JobPriority::kInteractive);
}

void PdfDocument::deactivate() {
  if (saveTimer_.isActive()) savePlace();
  if (!isReady()) return;
  // So that the same place is there at once when it is opened again.
  redrawing_ = jobs_.run(
      JobPriority::kPreload, this,
      [file = file_, sizes = layout_.sizes(), request = request(true)](const std::stop_token& stop) {
        auto overviews = drawFirstPages(*file, sizes, request, stop);
        file->forgetPages();
        return overviews;
      },
      [this](std::map<int, PdfSource::Overview> overviews) {
        overviews_ = std::move(overviews);
        tiles_.setLayout(std::make_shared<const PdfSource>(file_, layout_, overviews_));
      });
}

void PdfDocument::take(PdfStep step) {
  const bool isFirst = file_ == nullptr;
  file_ = std::move(step.file);
  overviews_ = std::move(step.overviews);
  layout_ = PageLayout(std::move(step.sizes));
  auto source = std::make_shared<const PdfSource>(file_, layout_, overviews_, isFirst);
  if (isFirst) {
    tiles_.setSource(std::move(source));
    describe();
    Q_EMIT layoutChanged();
  } else {
    tiles_.setLayout(std::move(source));
  }
}

void PdfDocument::measure(JobPriority priority) {
  if (isMeasured_) return;
  measuring_ = jobs_.run(
      priority, this,
      [file = file_, sizes = layout_.sizes()](const std::stop_token& stop,
                                              Emitter<std::vector<QSizeF>>& emit) {
        return measurePages(*file, sizes, stop, [&emit](const std::vector<QSizeF>& known) { emit(known); });
      },
      [this](std::vector<QSizeF> sizes) { setSizes(std::move(sizes)); });
}

void PdfDocument::setSizes(std::vector<QSizeF> sizes) {
  if (sizes == layout_.sizes()) return;
  layout_ = PageLayout(std::move(sizes));
  // First where the pages are, then where to look: both reach the screen in the same frame.
  tiles_.setLayout(std::make_shared<const PdfSource>(file_, layout_, overviews_));
  Q_EMIT layoutChanged();
}

void PdfDocument::findBoxes(JobPriority priority) {
  const int page = std::clamp(place_.page, 0, layout_.count() - 1);
  findingBoxes_ = jobs_.run(
      priority, this, [file = file_, page](const std::stop_token&) { return file->blocks(page); },
      [this, page](const std::vector<QRectF>& blocks) {
        boxes_.clear();
        for (const QRectF& block : blocks)
          boxes_.append(block.translated(layout_.position(page)));
        Q_EMIT boxesChanged();
      });
}

void PdfDocument::moveTo(const PagePlace& place, int currentPage) {
  if (currentPage_ != currentPage) {
    currentPage_ = currentPage;
    describe();
  }
  if (place_ == place) return;
  place_ = place;
  saveTimer_.start();
}

void PdfDocument::savePlace() {
  saveTimer_.stop();
  if (origin_.isDraft) return;
  positions_.remember(origin_.name,
                      {{"page"_L1, place_.page}, {"offset"_L1, place_.offset}, {"zoom"_L1, place_.zoom}});
}

PdfLinkTarget PdfDocument::linkAt(QPointF place) const {
  if (layout_.isEmpty()) return {};
  const int page = layout_.pageAt(place.y());
  const auto links = file_->links(page);
  if (!links) return {};
  const QPointF onPage = place - layout_.position(page);
  const auto link =
      std::ranges::find_if(*links, [&](const PageLink& each) { return each.area.contains(onPage); });
  if (link == links->end()) return {};
  return {.page = link->page, .top = link->top, .url = QUrl(link->uri)};
}

qint64 PdfDocument::memoryCost() const {
  constexpr qint64 kFile = qint64{4} * 1024 * 1024;
  qint64 bytes = kFile;
  for (const auto& [page, overview] : overviews_)
    bytes += overview.image.sizeInBytes();
  return bytes;
}

QString PdfDocument::pageOfPages() const {
  if (layout_.isEmpty()) return {};
  return u"%1 / %2"_s.arg(std::min(currentPage_, layout_.count() - 1) + 1).arg(layout_.count());
}

void PdfDocument::describe() {
  QStringList facts;
  if (!layout_.isEmpty()) facts << pageOfPages();
  facts << info().mime.comment() << formatSize(info().stat.stx_size);
  setFacts(facts.join(u" · "_s));
}

}  // namespace peek
