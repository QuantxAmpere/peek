#include "viewers/markdown/MarkdownDocument.hpp"

#include <QFileInfo>
#include <QLocale>
#include <QUrl>

#include "core/Format.hpp"
#include "viewers/markdown/MarkdownParser.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr qsizetype kFirst = qsizetype{48} * 1024;         // enough for the first screens
constexpr std::uint64_t kMost = std::uint64_t{16} << 20U;  // longer ones are shown as text

QByteArray folderOf(const QByteArray& path) {
  return path.first(std::max<qsizetype>(1, path.lastIndexOf('/')));
}

}  // namespace

const ViewerType MarkdownDocument::kType = {
    .name = "markdown",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Markdown/MarkdownView.qml"_s),
    .match =
        [](const FileInfo& info) {
          if (!info.isLocal() || !info.isRegular() || info.stat.stx_size == 0 || info.stat.stx_size > kMost)
            return 0;
          return info.mime.inherits(u"text/markdown"_s) ? 10 : 0;
        },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<MarkdownDocument>(info, context);
    },
    .preload = Preload::kAlways,
    .keys = KeyGroup::kDocument,
    .side = Side::kText,
    .warmUp = ":/qt/qml/Peek/Viewers/Markdown/warmup.md",
};

MarkdownDocument::MarkdownDocument(const FileInfo& info, const Context& context)
    : Document(info), jobs_(context.jobs), flow_(context.jobs, folderOf(info.path)), source_(context.jobs) {
  setFacts(info.mime.comment() + u" · "_s + formatSize(info.stat.stx_size));
}

void MarkdownDocument::load(JobPriority priority) {
  loading_ = jobs_.run(
      priority, this,
      [request = TextRequest{.path = info().path}, lay = flow_.layouter()](
          const std::stop_token& stop, Emitter<Result<Loaded>>& emit) -> Result<Loaded> {
        auto file = loadText(request, stop, [](const std::shared_ptr<const TextFile>&) {});
        if (!file) return std::unexpected(file.error());
        const QByteArrayView text = (*file)->data();
        const auto make = [&](QByteArrayView part, bool isAll) {
          auto document = std::make_shared<const MarkdownBlock>(parseMarkdown(part));
          auto layout = std::make_shared<const FlowLayout>(lay(*document, stop));
          return Loaded{
              .file = *file, .document = std::move(document), .layout = std::move(layout), .isAll = isAll};
        };
        if (text.size() > 2 * kFirst) {
          const qsizetype end = text.first(kFirst).lastIndexOf("\n\n");
          if (end > 0) emit(make(text.first(end + 1), false));
        }
        return make(text, true);
      },
      [this](Result<Loaded> loaded) {
        if (loaded)
          take(*std::move(loaded));
        else
          fail(loaded.error());
      });
}

void MarkdownDocument::take(Loaded loaded) {
  if (!source_.file()) source_.setFile(std::move(loaded.file));
  flow_.set(std::move(loaded.document), std::move(loaded.layout));
  if (loaded.isAll) source_.setLanguage("markdown", JobPriority::kInteractive);
  setStage(loaded.isAll ? Stage::kReady : Stage::kPartial);
}

void MarkdownDocument::activate() {
  loading_.setPriority(JobPriority::kInteractive);
}

void MarkdownDocument::deactivate() {
  flow_.dropPictures();
}

qint64 MarkdownDocument::memoryCost() const {
  // A laid out text needs far more than the text itself.
  return source_.file() ? 60 * source_.file()->data().size() : 0;
}

QUrl MarkdownDocument::follow(const QString& target) {
  if (target.startsWith(MarkdownLayouter::kDetails)) {
    flow_.toggle(QStringView(target).sliced(MarkdownLayouter::kDetails.size()).toInt());
    return {};
  }
  const QUrl folder = QUrl::fromLocalFile(QFile::decodeName(folderOf(info().path)) + u'/');
  return folder.resolved(QUrl(target));
}

}  // namespace peek
