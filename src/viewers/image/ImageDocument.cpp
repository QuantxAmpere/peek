#include "viewers/image/ImageDocument.hpp"

#include "core/Format.hpp"
#include "viewers/image/CameraFacts.hpp"
#include "viewers/image/PictureSource.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr qint64 kMostPreloaded = qint64{50} * 1000 * 1000;  // pixels
constexpr double kMegapixel = 1e6;

}  // namespace

const ViewerType ImageDocument::kType = {
    .name = "image",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Image/ImageView.qml"_s),
    .match =
        [](const FileInfo& info) {
          return info.isLocal() && info.exists && info.mime.name().startsWith("image/"_L1) ? 10 : 0;
        },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<ImageDocument>(info, context);
    },
    .preload = Preload::kAlways,
    .keys = KeyGroup::kImage,
    .warmUp = ":/qt/qml/Peek/Viewers/Image/warmup.png",
};

ImageDocument::ImageDocument(const FileInfo& info, const Context& context)
    : Document(info),
      jobs_(context.jobs),
      tiles_(context.jobs),
      editor_(context.jobs, info),
      player_(context.jobs, info.path) {
  describe();
  connect(&editor_, &ImageEditor::changed, this, [this] { setUnsaved(editor_.isUnsaved()); });
  connect(&editor_, &ImageEditor::saved, this, &Document::saved);
  connect(&player_, &FramePlayer::frameShown, this, [this](const QImage& frame) {
    tiles_.setSource(std::make_shared<const PictureSource>(frame, frame.size()));
  });
}

void ImageDocument::load(JobPriority priority) {
  start(priority, priority == JobPriority::kPreload ? kMostPreloaded : 0);
  readingFacts_ = jobs_.run(
      priority, this, [path = info().path](const std::stop_token&) { return cameraFacts(path); },
      [this](const QString& facts) {
        camera_ = facts;
        describe();
      });
}

void ImageDocument::start(JobPriority priority, qint64 mostPixels) {
  isPostponed_ = false;
  loading_ = jobs_.run(
      priority, this,
      [request = ImageRequest{.info = info(), .mostPixels = mostPixels}](
          const std::stop_token& stop, Emitter<Result<ImageStep>>& emit) -> Result<ImageStep> {
        const auto publish = [&emit](ImageStep step) { emit(Result<ImageStep>(std::move(step))); };
        return loadImage(request, stop, publish, [&emit] { return emit.due(); });
      },
      [this](Result<ImageStep> step) {
        if (!step) {
          fail(step.error());
          return;
        }
        take(*std::move(step));
      });
}

void ImageDocument::activate() {
  isActive_ = true;
  loading_.setPriority(JobPriority::kInteractive);
  readingFacts_.setPriority(JobPriority::kInteractive);
  if (isPostponed_) start(JobPriority::kInteractive, 0);
  if (isAnimated_) player_.start();
}

void ImageDocument::deactivate() {
  isActive_ = false;
  player_.stop();
  editor_.refresh();
}

void ImageDocument::take(ImageStep step) {
  if (!step.size.isEmpty() && (size_ != step.size || isScalable_ != step.isScalable)) {
    size_ = step.size;
    isScalable_ = step.isScalable;
    describe();
    Q_EMIT sizeChanged();
  }
  if (step.isFinal && !step.isAnimated && !step.isScalable)
    editor_.setPossible(true, step.source != nullptr && step.source->hasAlpha());
  if (step.source) {
    if (step.bytes > 0) bytes_ = step.bytes;
    tiles_.setSource(std::move(step.source));
    setStage(step.isFinal ? Stage::kReady : Stage::kPartial);
  }
  isAnimated_ = step.isAnimated;
  isPostponed_ = step.isPostponed;
  if (isPostponed_ && isActive_) start(JobPriority::kInteractive, 0);
  if (isAnimated_ && isActive_) player_.start();
}

void ImageDocument::describe() {
  QStringList facts;
  if (!size_.isEmpty()) {
    facts << u"%1 × %2"_s.arg(size_.width(), 0, 'f', 0).arg(size_.height(), 0, 'f', 0);
    const double megapixels = size_.width() * size_.height() / kMegapixel;
    if (!isScalable_ && megapixels >= 1)
      facts << QString::number(megapixels, 'f', megapixels < 10 ? 1 : 0) + u" MP"_s;
  }
  const QString kind = info().mime.comment();
  facts << kind.first(std::min<qsizetype>(1, kind.size())).toUpper() +
               kind.sliced(std::min<qsizetype>(1, kind.size()));
  facts << formatSize(info().stat.stx_size);
  facts << camera_;
  facts.removeAll(QString());
  setFacts(facts.join(u" · "_s));
}

}  // namespace peek
