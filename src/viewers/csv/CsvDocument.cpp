#include "viewers/csv/CsvDocument.hpp"

#include <QLocale>

#include "core/Format.hpp"
#include "theme/Theme.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr qint64 kMostPreloaded = qint64{16} * 1024 * 1024;

QString separatorName(char separator) {
  if (separator == '\t') return u"separated by tabs"_s;
  return separator == ',' ? QString() : u"separated by %1"_s.arg(QLatin1Char(separator));
}

}  // namespace

const ViewerType CsvDocument::kType = {
    .name = "csv",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Csv/CsvView.qml"_s),
    .match =
        [](const FileInfo& info) {
          if (!info.isLocal() || !info.isRegular() || info.stat.stx_size == 0) return 0;
          const bool isTable =
              info.mime.inherits(u"text/csv"_s) || info.mime.inherits(u"text/tab-separated-values"_s);
          return isTable ? 10 : 0;
        },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<CsvDocument>(info, context);
    },
    .preload = Preload::kAlways,
    .keys = KeyGroup::kDocument,
    .side = Side::kText,
    .warmUp = ":/qt/qml/Peek/Viewers/Csv/warmup.csv",
};

CsvDocument::CsvDocument(const FileInfo& info, const Context& context) : Document(info), jobs_(context.jobs) {
  describe();
}

void CsvDocument::load(JobPriority priority) {
  start(priority, priority == JobPriority::kPreload ? kMostPreloaded : TextFile::kMost);
}

void CsvDocument::start(JobPriority priority, qint64 most) {
  isPostponed_ = false;
  const Theme* theme = Theme::instance();
  loading_ = jobs_.run(
      priority, this,
      [request = TextRequest{.path = info().path, .most = most},
       font = theme != nullptr ? theme->fontUi() : QFont()](const std::stop_token& stop,
                                                            Emitter<Result<Loaded>>& emit) -> Result<Loaded> {
        std::optional<CsvFile::Format> format;
        const auto open = [&](RawText text, bool isAll) {
          if (!format) format = CsvFile::guess(text.utf8);
          Loaded loaded{
              .file = CsvFile::index(std::move(text), *format, stop), .columns = {}, .isAll = isAll};
          if (loaded.file) loaded.columns = CsvColumns::find(*loaded.file, font);
          return loaded;
        };
        auto text =
            readText(request, stop, [&](RawText beginning) { emit(open(std::move(beginning), false)); });
        if (!text) return std::unexpected(text.error());
        return open(*std::move(text), true);
      },
      [this, most](Result<Loaded> loaded) {
        if (!loaded) {
          fail(loaded.error());
          return;
        }
        if (!loaded->file) return;
        if (loaded->isAll) isPostponed_ = loaded->file->text().isCut && most < TextFile::kMost;
        take(*std::move(loaded));
        if (isPostponed_ && isActive_) start(JobPriority::kInteractive, TextFile::kMost);
      });
}

void CsvDocument::take(Loaded loaded) {
  if (content_.file()) {
    // The columns stay as they are: somebody may be looking at them already, or have moved them.
    content_.setLonger(std::move(loaded.file));
  } else {
    content_.setFile(std::move(loaded.file), loaded.columns);
  }
  describe();
  setStage(loaded.isAll ? Stage::kReady : Stage::kPartial);
}

void CsvDocument::activate() {
  isActive_ = true;
  loading_.setPriority(JobPriority::kInteractive);
  if (isPostponed_) start(JobPriority::kInteractive, TextFile::kMost);
}

void CsvDocument::describe() {
  QStringList facts;
  if (const auto& file = content_.file()) {
    const QLocale locale;
    const RawText& text = file->text();
    if (!text.isCut)
      facts << u"%1 × %2"_s.arg(locale.toString(file->rowCount()), locale.toString(content_.columnCount()));
    else if (text.utf8.size() > kMostPreloaded)
      facts << u"the first %1 of %2"_s.arg(formatSize(text.utf8.size()), formatSize(info().stat.stx_size));
    facts << separatorName(file->format().separator) << text.encoding;
  }
  facts << info().mime.comment() << formatSize(info().stat.stx_size);
  facts.removeAll(QString());
  setFacts(facts.join(u" · "_s));
}

}  // namespace peek
