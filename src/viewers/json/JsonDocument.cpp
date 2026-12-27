#include "viewers/json/JsonDocument.hpp"

#include <QLocale>

#include "core/Format.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

bool isLines(const QString& name) {
  return name.endsWith(".jsonl"_L1, Qt::CaseInsensitive) || name.endsWith(".ndjson"_L1, Qt::CaseInsensitive);
}

bool hasJsonName(const QString& name) {
  static const QStringList kEndings = {u".json"_s,  u".jsonl"_s, u".ndjson"_s, u".geojson"_s,
                                       u".json5"_s, u".jsonc"_s, u".ipynb"_s,  u".webmanifest"_s};
  return std::ranges::any_of(kEndings,
                             [&](const QString& each) { return name.endsWith(each, Qt::CaseInsensitive); });
}

}  // namespace

const ViewerType JsonDocument::kType = {
    .name = "json",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Json/JsonView.qml"_s),
    .match =
        [](const FileInfo& info) {
          // A longer one would be cut, and half a file is not a tree.
          if (!info.isLocal() || !info.isRegular() || info.stat.stx_size == 0 ||
              info.stat.stx_size > static_cast<std::uint64_t>(TextFile::kMost))
            return 0;
          return info.mime.inherits(u"application/json"_s) || hasJsonName(info.name()) ? 10 : 0;
        },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<JsonDocument>(info, context);
    },
    .preload = Preload::kAlways,
    .keys = KeyGroup::kDocument,
    .side = Side::kText,
    .warmUp = ":/qt/qml/Peek/Viewers/Json/warmup.json",
};

JsonDocument::JsonDocument(const FileInfo& info, const Context& context)
    : Document(info), jobs_(context.jobs), tree_(context.jobs), source_(context.jobs) {
  setFacts(info.mime.comment() + u" · "_s + formatSize(info.stat.stx_size));
}

void JsonDocument::load(JobPriority priority) {
  loading_ = jobs_.run(
      priority, this,
      [request = TextRequest{.path = info().path},
       lines = isLines(info().name())](const std::stop_token& stop) -> Result<Loaded> {
        auto text = readText(request, stop, [](const RawText&) {});
        if (!text) return std::unexpected(text.error());
        if (stop.stop_requested()) return Loaded();
        auto tree = JsonTree::parse(std::move(text->utf8), lines);
        if (tree) return Loaded{.rows = JsonRows::open(*std::move(tree)), .source = {}, .mistake = {}};
        // Reading it has changed the text, so that has to be read again.
        auto source = loadText(request, stop, [](const std::shared_ptr<const TextFile>&) {});
        if (!source) return std::unexpected(source.error());
        return Loaded{.rows = {}, .source = *std::move(source), .mistake = std::move(tree).error()};
      },
      [this](Result<Loaded> loaded) {
        if (loaded)
          take(*std::move(loaded));
        else
          fail(loaded.error());
      });
}

void JsonDocument::take(Loaded loaded) {
  if (loaded.source) {
    const qint64 line = loaded.source->lineAt(loaded.mistake.position);
    const qint64 column = loaded.mistake.position - loaded.source->lineStart(line) + 1;
    mistakeLine_ = static_cast<int>(line);
    mistake_ = u"Line %1, column %2: %3"_s.arg(QLocale().toString(line + 1), QLocale().toString(column),
                                               loaded.mistake.message);
    source_.setFile(std::move(loaded.source));
    source_.setLanguage("json", JobPriority::kInteractive);
    Q_EMIT mistakeChanged();
  } else if (loaded.rows) {
    const qint64 values = loaded.rows->tree().valueCount();
    setFacts((values == 1 ? u"1 value"_s : u"%1 values"_s.arg(QLocale().toString(values))) + u" · "_s +
             info().mime.comment() + u" · "_s + formatSize(info().stat.stx_size));
    tree_.setRows(std::move(loaded.rows));
  } else {
    return;  // stopped
  }
  setStage(Stage::kReady);
}

void JsonDocument::activate() {
  loading_.setPriority(JobPriority::kInteractive);
}

qint64 JsonDocument::memoryCost() const {
  qint64 cost = source_.file() ? source_.file()->data().size() : 0;
  if (const auto& rows = tree_.rows())
    cost += rows->tree().memoryCost() + (static_cast<qint64>(rows->all().size()) * 24);
  return cost;
}

void JsonDocument::loadSource() {
  if (source_.file()) return;
  loadingSource_ = jobs_.run(
      JobPriority::kInteractive, this,
      [request = TextRequest{.path = info().path}](const std::stop_token& stop) {
        return loadText(request, stop, [](const std::shared_ptr<const TextFile>&) {});
      },
      [this](Result<std::shared_ptr<const TextFile>> file) {
        if (!file) return;
        source_.setFile(*std::move(file));
        source_.setLanguage("json", JobPriority::kInteractive);
      });
}

}  // namespace peek
