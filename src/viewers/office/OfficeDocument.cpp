#include "viewers/office/OfficeDocument.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <algorithm>
#include <array>

#include "core/Format.hpp"
#include "viewers/office/Draft.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr int kVersion = 1;  // of what is in the cache

constexpr std::array kTexts = {"docx"_L1, "docm"_L1, "dotx"_L1, "doc"_L1, "odt"_L1, "ott"_L1, "rtf"_L1};
constexpr std::array kSlides = {"pptx"_L1, "pptm"_L1, "ppsx"_L1, "potx"_L1,
                                "ppt"_L1,  "pps"_L1,  "odp"_L1,  "otp"_L1};

QString suffixOf(const FileInfo& info) {
  return QFileInfo(info.name()).suffix().toLower();
}

bool isSlides(const FileInfo& info) {
  return std::ranges::contains(kSlides, suffixOf(info));
}

bool hasRightHead(const FileInfo& info) {
  // ZIP, the container of the old formats, which is also that of the new ones with a password, or RTF
  return info.head.startsWith("PK\x03\x04") || info.head.startsWith("\xd0\xcf\x11\xe0") ||
         info.head.startsWith("{\\rtf");
}

QString draftOf(const QString& output) {
  return output + u".draft"_s;
}

}  // namespace

const ViewerType OfficeDocument::kType = {
    .name = "office",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Office/OfficeView.qml"_s),
    // More than for archives and text, which these files are inside.
    .match =
        [](const FileInfo& info) {
          if (!info.isLocal() || !info.isRegular() || !hasRightHead(info)) return 0;
          return std::ranges::contains(kTexts, suffixOf(info)) || isSlides(info) ? 20 : 0;
        },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<OfficeDocument>(info, context);
    },
    .preload = Preload::kAfterPause,
    .keys = KeyGroup::kDocument,
    .warmUp = ":/qt/qml/Peek/Viewers/Office/warmup.docx",
};

OfficeDocument::OfficeDocument(const FileInfo& info, const Context& context)
    : Document(info), context_(context), converter_(OfficeConverter::shared(context.jobs)) {
  connect(converter_.get(), &OfficeConverter::finished, this,
          [this](const QString& output, const std::optional<Error>& error) {
            if (output != output_ || !isWaiting_) return;
            isWaiting_ = false;
            if (error)
              fail(*error);
            else
              showPdf();
          });
  connect(converter_.get(), &OfficeConverter::dropped, this, [this](const QString& output) {
    if (output != output_ || !isWaiting_) return;
    isWaiting_ = false;
    if (isActive_) convert();
  });
  describe();
}

OfficeDocument::~OfficeDocument() = default;

void OfficeDocument::load(JobPriority priority) {
  priority_ = priority;

  struct Found {
    QString output;
    bool isThere = false;
  };

  looking_ = context_.jobs.run(
      priority, this,
      [&cache = context_.cache, info = info()](const std::stop_token&) {
        const QString output = cache.path(u"office"_s, info, kVersion);
        QDir().mkpath(QFileInfo(output).path());
        return Found{.output = output, .isThere = DiskCache::use(output)};
      },
      [this](const Found& found) {
        output_ = found.output;
        if (found.isThere) {
          showPdf();
          return;
        }
        if (!isWarmUp()) convert();
        makeDraft();
      });
}

void OfficeDocument::convert() {
  isWaiting_ = true;
  converter_->convert({.path = info().path,
                       .suffix = suffixOf(info()),
                       .format = u"pdf"_s,
                       .output = output_,
                       .profile = context_.cache.folder() + u"/"_s + DiskCache::kOfficeProfile,
                       .isPreload = !isActive_});
}

void OfficeDocument::makeDraft() {
  drafting_ = context_.jobs.run(
      priority_, this,
      [path = info().path, suffix = suffixOf(info()),
       output = draftOf(output_)](const std::stop_token& stop) {
        const Result<Draft> draft = Draft::read(path, suffix, stop);
        return draft && !stop.stop_requested() && draft->write(output);
      },
      [this](bool isThere) {
        if (isThere && !pdf_) showDraft();
      });
}

std::unique_ptr<PdfDocument> OfficeDocument::open(const QString& path, bool isDraft) {
  FileInfo file;
  file.path = QFile::encodeName(path);
  file.exists = true;
  // Slides are seen one at a time.
  auto pdf = std::make_unique<PdfDocument>(
      file, context_,
      PdfDocument::Origin{.name = info().path,
                          .firstPlace = {.page = 0, .offset = 0, .zoom = isSlides(info()) ? -1.0 : 0},
                          .isDraft = isDraft});
  connect(pdf.get(), &Document::factsChanged, this, &OfficeDocument::describe);
  pdf->load(priority_);
  if (isActive_) pdf->activate();
  return pdf;
}

void OfficeDocument::showDraft() {
  draft_ = open(draftOf(output_), true);
  connect(draft_.get(), &Document::stageChanged, this, [this] {
    if (draft_->isLoading()) return;
    // It stays open without its name.
    removing_ = context_.jobs.run(
        JobPriority::kPreload, this,
        [path = draftOf(output_)](const std::stop_token&) { return QFile::remove(path); }, [](bool) {});
    if (stage() != Stage::kLoading || draft_->error()) return;
    // There is nothing more to come while warming up.
    if (!isWarmUp())
      setStage(Stage::kPartial);
    else if (draft_->isReady())
      setStage(Stage::kReady);
  });
  Q_EMIT draftChanged();
}

void OfficeDocument::showPdf() {
  drafting_.cancel();
  pdf_ = open(output_, false);
  // Where someone has gone to in the draft.
  // The draft of a long text ends early; a place behind that comes from an earlier time.
  if (draft_ && pdf_->place().page < draft_->layout().count())
    pdf_->moveTo(draft_->place(), draft_->place().page);
  connect(pdf_.get(), &Document::stageChanged, this, [this] {
    if (pdf_->error()) {
      fail(*pdf_->error());
      return;
    }
    if (pdf_->stage() != stage() && pdf_->stage() != Stage::kLoading) setStage(pdf_->stage());
    describe();
  });
  Q_EMIT pdfChanged();
}

void OfficeDocument::dropDraft() {
  if (!draft_ || !pdf_) return;
  // Whoever is showing it lets go of it first.
  draft_.release()->deleteLater();
  Q_EMIT draftChanged();
}

void OfficeDocument::activate() {
  isActive_ = true;
  priority_ = JobPriority::kInteractive;
  looking_.setPriority(priority_);
  drafting_.setPriority(priority_);
  if (draft_) draft_->activate();
  if (pdf_) pdf_->activate();
  if (isWaiting_)
    converter_->hurry(output_);
  else if (!output_.isEmpty() && !pdf_ && !error() && !isWarmUp())
    convert();
}

void OfficeDocument::deactivate() {
  isActive_ = false;
  dropDraft();
  if (draft_) draft_->deactivate();
  if (pdf_) pdf_->deactivate();
}

qint64 OfficeDocument::memoryCost() const {
  return (draft_ ? draft_->memoryCost() : 0) + (pdf_ ? pdf_->memoryCost() : 0);
}

void OfficeDocument::describe() {
  const PdfDocument* shown = pdf_ && !pdf_->isLoading() ? pdf_.get() : draft_.get();
  QStringList facts = {shown != nullptr ? shown->pageOfPages() : QString(), info().mime.comment(),
                       formatSize(info().stat.stx_size)};
  facts.removeAll(QString());
  setFacts(facts.join(u" · "_s));
}

}  // namespace peek
