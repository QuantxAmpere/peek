#include "viewers/code/CodeDocument.hpp"

#include <QLocale>

#include "core/Format.hpp"
#include "text/Languages.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr qint64 kMostPreloaded = qint64{16} * 1024 * 1024;

}  // namespace

const ViewerType CodeDocument::kType = {
    .name = "code",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Code/CodeView.qml"_s),
    .match =
        [](const FileInfo& info) {
          if (!info.isLocal() || !info.isRegular() || info.stat.stx_size == 0) return 0;
          if (info.mime.inherits(u"text/plain"_s)) return 5;
          // Many names say what is inside although the desktop does not know that it is text.
          if (!languageOf(info.name(), {}).isEmpty()) return 4;
          // And then there are copies like notes.txt.bak, and names that say nothing at all.
          return info.isText ? 2 : 0;
        },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<CodeDocument>(info, context);
    },
    .preload = Preload::kAlways,
    .keys = KeyGroup::kDocument,
    .side = Side::kText,
    .warmUp = ":/qt/qml/Peek/Viewers/Code/warmup.cpp.txt",
};

CodeDocument::CodeDocument(const FileInfo& info, const Context& context)
    : Document(info), jobs_(context.jobs), content_(context.jobs) {
  describe();
}

void CodeDocument::load(JobPriority priority) {
  start(priority, priority == JobPriority::kPreload ? kMostPreloaded : TextFile::kMost);
}

void CodeDocument::start(JobPriority priority, qint64 most) {
  using Loaded = Result<std::shared_ptr<const TextFile>>;
  isPostponed_ = false;
  loading_ = jobs_.run(
      priority, this,
      [request = TextRequest{.path = info().path, .most = most, .takesBytes = true}](
          const std::stop_token& stop, Emitter<std::pair<Loaded, bool>>& emit) {
        Loaded whole = loadText(request, stop, [&emit](std::shared_ptr<const TextFile> beginning) {
          emit({std::move(beginning), false});
        });
        return std::pair(std::move(whole), true);
      },
      [this, priority, most](std::pair<Loaded, bool> loaded) {
        auto& [file, isAll] = loaded;
        if (!file) {
          fail(file.error());
          return;
        }
        if (isAll) isPostponed_ = (*file)->isCut() && most < TextFile::kMost;
        take(*std::move(file), priority);
        setStage(isAll ? Stage::kReady : Stage::kPartial);
        if (isPostponed_ && isActive_) start(JobPriority::kInteractive, TextFile::kMost);
      });
}

void CodeDocument::take(std::shared_ptr<const TextFile> file, JobPriority priority) {
  const QByteArray language = languageOf(info().name(), file->line(0));
  content_.setFile(std::move(file));
  content_.setLanguage(language, isActive_ ? JobPriority::kInteractive : priority);
  describe();
}

void CodeDocument::activate() {
  isActive_ = true;
  loading_.setPriority(JobPriority::kInteractive);
  content_.setPriority(JobPriority::kInteractive);
  if (isPostponed_) start(JobPriority::kInteractive, TextFile::kMost);
}

void CodeDocument::describe() {
  QStringList facts;
  if (const auto& file = content_.file()) {
    const QLocale locale;
    if (file->isCut() && isReady()) {
      facts << u"the first %1 of %2"_s.arg(formatSize(file->data().size()), formatSize(info().stat.stx_size));
    } else if (!file->isCut()) {
      facts << (file->lineCount() == 1 ? u"1 line"_s : u"%1 lines"_s.arg(locale.toString(file->lineCount())));
    }
    facts << file->encoding();
  }
  const QString kind = info().mime.comment();
  facts << kind.first(std::min<qsizetype>(1, kind.size())).toUpper() +
               kind.sliced(std::min<qsizetype>(1, kind.size()));
  facts << formatSize(info().stat.stx_size);
  facts.removeAll(QString());
  setFacts(facts.join(u" · "_s));
}

}  // namespace peek
