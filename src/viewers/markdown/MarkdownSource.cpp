#include "viewers/markdown/MarkdownSource.hpp"

#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QUrl>
#include <algorithm>

#include "theme/Theme.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;

constexpr int kLargestPicture = 2560;  // pixels; the column is not wider than that on any screen

// The file that a picture is in, empty if it is not on this computer.
QString fileOf(const QString& source, const QByteArray& folder) {
  const QUrl url(source);
  if (url.isLocalFile()) return url.toLocalFile();
  if (!url.scheme().isEmpty() || source.startsWith("//"_L1)) return {};
  const QString path = url.path(QUrl::FullyDecoded);
  return path.isEmpty() ? QString() : QDir(QFile::decodeName(folder)).absoluteFilePath(path);
}

QSizeF sizeOf(const QString& source, const QByteArray& folder) {
  const QString path = fileOf(source, folder);
  if (path.isEmpty()) return {};
  QImageReader reader(path);
  reader.setAutoTransform(true);
  const QSize size = reader.size();
  return reader.transformation().testFlag(QImageIOHandler::TransformationRotate90) ? size.transposed() : size;
}

}  // namespace

MarkdownSource::MarkdownSource(JobPool& jobs, QByteArray folder, QObject* parent)
    : FlowSource(parent), jobs_(jobs), folder_(std::move(folder)) {
  if (const Theme* theme = Theme::instance()) {
    connect(theme, &Theme::changed, this, &MarkdownSource::layOut);
    connect(theme, &Theme::fontsChanged, this, &MarkdownSource::layOut);
  }
}

std::function<FlowLayout(const MarkdownBlock&, const std::stop_token&)> MarkdownSource::layouter() const {
  const Theme* theme = Theme::instance();
  TextLayouter texts = theme == nullptr ? TextLayouter(QFont(), QFont(), Palette())
                                        : TextLayouter(theme->fontUi(), theme->fontMono(), theme->palette());
  return [texts = std::move(texts), view = view_, folder = folder_](const MarkdownBlock& document,
                                                                    const std::stop_token& stop) {
    MarkdownLayouter layouter(texts, view,
                              [&folder](const QString& source) { return sizeOf(source, folder); });
    return layouter.lay(document, stop);
  };
}

void MarkdownSource::set(std::shared_ptr<const MarkdownBlock> document,
                         std::shared_ptr<const FlowLayout> layout) {
  document_ = std::move(document);
  if (layout->width == view_.width) {
    layout_ = std::move(layout);
    Q_EMIT layoutChanged();
  } else {
    layOut();  // the window has changed in the meantime
  }
}

void MarkdownSource::layOut() {
  if (!document_) return;
  auto lay = layouter();
  layingOut_ = jobs_.run(
      JobPriority::kInteractive, this,
      [document = document_, lay = std::move(lay)](const std::stop_token& stop) {
        FlowLayout layout = lay(*document, stop);
        return stop.stop_requested() ? nullptr : std::make_shared<const FlowLayout>(std::move(layout));
      },
      [this](std::shared_ptr<const FlowLayout> layout) {
        if (!layout) return;
        layout_ = std::move(layout);
        Q_EMIT layoutChanged();
      });
}

void MarkdownSource::setView(double width, double scale) {
  if (width <= 0 || (view_.width == width && view_.scale == scale)) return;
  view_.width = width;
  view_.scale = scale;
  layOut();
}

void MarkdownSource::toggle(int details) {
  if (!view_.toggled.remove(details)) view_.toggled.insert(details);
  layOut();
}

QImage MarkdownSource::picture(const QString& source) {
  const auto known = pictures_.constFind(source);
  if (known != pictures_.cend()) return *known;
  if (!loading_.contains(source)) {
    // Not now: this is in the middle of a frame.
    loading_[source] = {};
    QMetaObject::invokeMethod(
        this,
        [this, source] {
          loading_[source] = jobs_.run(
              JobPriority::kInteractive, this,
              [path = fileOf(source, folder_)](const std::stop_token&) {
                QImageReader reader(path);
                reader.setAutoTransform(true);
                const QSize size = reader.size();
                if (std::max(size.width(), size.height()) > kLargestPicture)
                  reader.setScaledSize(size.scaled(kLargestPicture, kLargestPicture, Qt::KeepAspectRatio));
                return reader.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
              },
              [this, source](QImage image) {
                loading_.erase(source);
                pictures_.insert(source, std::move(image));
                Q_EMIT pictureLoaded(source);
              });
        },
        Qt::QueuedConnection);
  }
  return {};
}

}  // namespace peek
