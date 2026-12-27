#include "viewers/office/SheetDocument.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <algorithm>
#include <array>

#include "core/Format.hpp"
#include "theme/Theme.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr int kVersion = 1;  // of what is in the cache

constexpr std::array kDirect = {"xlsx"_L1, "xlsm"_L1, "xltx"_L1, "xltm"_L1};
constexpr std::array kOthers = {"xls"_L1, "xlt"_L1, "xlsb"_L1, "ods"_L1, "ots"_L1};

QString suffixOf(const FileInfo& info) {
  return QFileInfo(info.name()).suffix().toLower();
}

bool isDirect(const FileInfo& info) {
  // With a password, they are in another container.
  return std::ranges::contains(kDirect, suffixOf(info)) && info.head.startsWith("PK\x03\x04");
}

}  // namespace

const ViewerType SheetDocument::kType = {
    .name = "sheet",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Office/SheetView.qml"_s),
    .match =
        [](const FileInfo& info) {
          if (!info.isLocal() || !info.isRegular()) return 0;
          const bool isOffice =
              info.head.startsWith("PK\x03\x04") || info.head.startsWith("\xd0\xcf\x11\xe0");
          const QString suffix = suffixOf(info);
          return isOffice &&
                         (std::ranges::contains(kDirect, suffix) || std::ranges::contains(kOthers, suffix))
                     ? 20
                     : 0;
        },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<SheetDocument>(info, context);
    },
    .preload = Preload::kAfterPause,
    .keys = KeyGroup::kSheet,
    .warmUp = ":/qt/qml/Peek/Viewers/Office/warmup.xlsx",
};

SheetDocument::SheetDocument(const FileInfo& info, const Context& context)
    : Document(info), context_(context) {
  describe();
}

void SheetDocument::load(JobPriority priority) {
  priority_ = priority;
  // Those in the resources have no first bytes.
  if (isDirect(info()) || info().path.startsWith(':'))
    open(info().path);
  else
    lookIntoCache();
}

void SheetDocument::lookIntoCache() {
  converter_ = OfficeConverter::shared(context_.jobs);
  connect(converter_.get(), &OfficeConverter::finished, this,
          [this](const QString& output, const std::optional<Error>& error) {
            if (output != output_ || !isWaiting_) return;
            setWaiting(false);
            if (error)
              fail(*error);
            else
              open(QFile::encodeName(output_));
          });
  connect(converter_.get(), &OfficeConverter::dropped, this, [this](const QString& output) {
    if (output != output_ || !isWaiting_) return;
    setWaiting(false);
    if (isActive_) convert();
  });

  struct Found {
    QString output;
    bool isThere = false;
  };

  opening_ = context_.jobs.run(
      priority_, this,
      [&cache = context_.cache, info = info()](const std::stop_token&) {
        const QString output = cache.path(u"office"_s, info, kVersion);
        QDir().mkpath(QFileInfo(output).path());
        return Found{.output = output, .isThere = DiskCache::use(output)};
      },
      [this](const Found& found) {
        output_ = found.output;
        if (found.isThere)
          open(QFile::encodeName(output_));
        else
          convert();
      });
}

void SheetDocument::convert() {
  setWaiting(true);
  converter_->convert({.path = info().path,
                       .suffix = suffixOf(info()),
                       .format = u"xlsx"_s,
                       .output = output_,
                       .profile = context_.cache.folder() + u'/' + DiskCache::kOfficeProfile,
                       .isPreload = !isActive_});
}

void SheetDocument::open(const QByteArray& path) {
  opening_ = context_.jobs.run(
      priority_, this, [path](const std::stop_token& stop) { return Workbook::read(path, stop); },
      [this](Result<std::shared_ptr<const Workbook>> book) {
        if (!book) {
          fail(book.error());
          return;
        }
        book_ = *std::move(book);
        known_.resize(book_->sheets.size());
        sheet_ = std::clamp(book_->active, 0, static_cast<int>(book_->sheets.size()) - 1);
        Q_EMIT sheetsChanged();
        Q_EMIT sheetChanged();
        read(sheet_);
      });
}

void SheetDocument::read(int index) {
  const Theme* theme = Theme::instance();
  reading_ = context_.jobs.run(
      priority_, this,
      [book = book_, index, font = theme != nullptr ? theme->fontUi() : QFont()](
          const std::stop_token& stop, Emitter<Result<Loaded>>& emit) -> Result<Loaded> {
        auto sheet = Sheet::read(book, index, stop, [&](std::shared_ptr<const Sheet> beginning) {
          auto widths = SheetContent::widthsOf(*beginning, font);
          emit(Loaded{.sheet = std::move(beginning), .widths = std::move(widths), .isAll = false});
        });
        if (!sheet) return std::unexpected(sheet.error());
        auto widths = SheetContent::widthsOf(**sheet, font);
        return Loaded{.sheet = *std::move(sheet), .widths = std::move(widths), .isAll = true};
      },
      [this, index](Result<Loaded> loaded) {
        if (loaded)
          take(index, *std::move(loaded));
        else
          fail(loaded.error());
      });
}

void SheetDocument::take(int index, Loaded loaded) {
  Loaded& known = known_[static_cast<std::size_t>(index)];
  // The columns stay as they are: somebody may be looking at them already, or have moved them.
  const bool isLonger = known.sheet && known.widths.size() == loaded.widths.size();
  known = std::move(loaded);
  if (isLonger)
    content_.setLonger(known.sheet);
  else
    content_.setSheet(known.sheet, known.widths);
  describe();
  setStage(known.isAll ? Stage::kReady : Stage::kPartial);
}

void SheetDocument::showSheet(int index) {
  if (index == sheet_ || index < 0 || index >= std::ssize(known_)) return;
  sheet_ = index;
  const Loaded& known = known_[static_cast<std::size_t>(index)];
  reading_.cancel();
  content_.setSheet(known.sheet, known.widths);
  if (!known.isAll) read(index);
  describe();
  Q_EMIT sheetChanged();
}

void SheetDocument::activate() {
  isActive_ = true;
  priority_ = JobPriority::kInteractive;
  opening_.setPriority(priority_);
  reading_.setPriority(priority_);
  if (isWaiting_)
    converter_->hurry(output_);
  else if (converter_ && !output_.isEmpty() && !book_ && !error() && stage() == Stage::kLoading)
    opening_ = {}, lookIntoCache();
}

void SheetDocument::deactivate() {
  isActive_ = false;
}

void SheetDocument::setWaiting(bool isWaiting) {
  isWaiting_ = isWaiting;
  Q_EMIT convertingChanged();
}

QStringList SheetDocument::sheets() const {
  QStringList names;
  if (!book_) return names;
  for (const Workbook::Entry& sheet : book_->sheets)
    names << sheet.name;
  return names;
}

qint64 SheetDocument::memoryCost() const {
  std::size_t bytes = 0;
  for (const Loaded& each : known_) {
    if (each.sheet) bytes += each.sheet->cells.size() * sizeof(SheetCell);
  }
  return static_cast<qint64>(bytes);
}

void SheetDocument::describe() {
  QStringList facts;
  if (const auto& sheet = content_.sheet()) {
    facts << u"%1 × %2"_s.arg(formatCount(static_cast<std::uint64_t>(sheet->rowCount())),
                              formatCount(static_cast<std::uint64_t>(sheet->columns)));
    if (sheet->isCut) facts << u"only the beginning"_s;
    if (sheet->hasPictures) facts << u"without its charts and pictures"_s;
  }
  facts << info().mime.comment() << formatSize(info().stat.stx_size);
  setFacts(facts.join(u" · "_s));
}

}  // namespace peek
