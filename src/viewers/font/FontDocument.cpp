#include "viewers/font/FontDocument.hpp"

#include <QFile>
#include <QSet>
#include <algorithm>

#include "core/Format.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;
using std::chrono_literals::operator""ms;

constexpr auto kRest = 60ms;
constexpr qint64 kMostBytes = qint64{512} << 20;

QVariantMap option(qsizetype value, const QString& label) {
  return {{u"value"_s, QString::number(value)}, {u"label"_s, label}};
}

}  // namespace

const ViewerType FontDocument::kType = {
    .name = "font",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Font/FontView.qml"_s),
    .match =
        [](const FileInfo& info) {
          static const QSet<QString> kTypes = {u"font/ttf"_s,
                                               u"font/otf"_s,
                                               u"font/collection"_s,
                                               u"font/woff"_s,
                                               u"font/woff2"_s,
                                               u"application/x-font-ttf"_s,
                                               u"application/x-font-otf"_s,
                                               u"application/font-woff"_s,
                                               u"application/x-font-type1"_s};
          return info.isLocal() && info.isRegular() && kTypes.contains(info.mime.name()) ? 10 : 0;
        },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<FontDocument>(info, context);
    },
    .preload = Preload::kAlways,
    .keys = KeyGroup::kDocument,
};

FontDocument::FontDocument(const FileInfo& info, const Context& context)
    : Document(info), jobs_(context.jobs), rows_(*this) {
  setFacts(info.mime.comment() + u" · "_s + formatSize(info.stat.stx_size));
  rest_.setSingleShot(true);
  rest_.setInterval(kRest);
  connect(&rest_, &QTimer::timeout, &rows_, &GlyphRows::redraw);
}

Result<FontDocument::Loaded> FontDocument::read(const QByteArray& path, QByteArray data, int index,
                                                QStringList faces) {
  if (data.isEmpty()) {
    QFile file(QFile::decodeName(path));
    if (!file.open(QIODevice::ReadOnly))
      return std::unexpected(Error{.kind = Error::Kind::kNoPermission, .detail = file.errorString()});
    if (file.size() > kMostBytes) return std::unexpected(Error{.kind = Error::Kind::kTooLarge, .detail = {}});
    data = file.readAll();
  }
  auto font = FontFace::open(data, index);
  if (!font) return std::unexpected(font.error());
  Loaded loaded{.data = data, .font = *font, .facts = FontFacts::read(**font), .faces = std::move(faces)};
  if (loaded.faces.isEmpty()) loaded.faces = FontFacts::faceNames(data);
  return loaded;
}

void FontDocument::load(JobPriority priority) {
  open(priority);
}

void FontDocument::open(JobPriority priority) {
  loading_ = jobs_.run(
      priority, this,
      [path = info().path, data = data_, index = index_, faces = faces_](const std::stop_token&) {
        return read(path, data, index, faces);
      },
      [this](Result<Loaded> loaded) {
        if (loaded)
          take(*std::move(loaded));
        else
          fail(loaded.error());
      });
}

void FontDocument::take(Loaded loaded) {
  data_ = std::move(loaded.data);
  font_ = std::move(loaded.font);
  faces_ = std::move(loaded.faces);
  const bool isEdited = !sample_.isEmpty() && sample_ != facts_.sample;
  facts_ = std::move(loaded.facts);
  if (!isEdited) sample_ = facts_.sample;
  places_.clear();
  for (const FontAxis& axis : facts_.axes)
    places_.append(axis.usual);
  // Some begin with their thinnest look.
  const auto regular = std::ranges::find(facts_.instances, u"Regular"_s, &FontInstance::name);
  if (regular != facts_.instances.end()) places_ = {regular->axes.begin(), regular->axes.end()};
  rows_.setBlocks(facts_.blocks);
  QString facts = facts_.style;
  if (faces_.size() > 1)
    facts += u" · "_s + formatCount(static_cast<std::uint64_t>(faces_.size())) + u" fonts"_s;
  if (!facts_.axes.empty()) facts += u" · variable"_s;
  facts += u" · "_s + formatCount(static_cast<std::uint64_t>(facts_.glyphs)) + u" glyphs · "_s +
           facts_.format + u" · "_s + formatSize(info().stat.stx_size);
  setFacts(facts);
  Q_EMIT this->loaded();
  Q_EMIT sampleChanged();
  Q_EMIT lookChanged();
  setStage(Stage::kReady);
}

void FontDocument::activate() {
  loading_.setPriority(JobPriority::kInteractive);
}

qint64 FontDocument::memoryCost() const {
  constexpr qint64 kPerGlyph = 8;
  return data_.size() + (facts_.glyphs * kPerGlyph) + rows_.memoryCost();
}

QVariantList FontDocument::details() const {
  QVariantList rows;
  const auto add = [&rows](const QString& label, const QString& value) {
    if (!value.isEmpty()) rows.append(QVariantMap{{u"label"_s, label}, {u"value"_s, value}});
  };
  add(u"Style"_s, facts_.style);
  add(u"Characters"_s, formatCount(static_cast<std::uint64_t>(facts_.characters)));
  add(u"Glyphs"_s, formatCount(static_cast<std::uint64_t>(facts_.glyphs)));
  add(u"Format"_s, facts_.format);
  add(u"Version"_s, facts_.version);
  add(u"Designer"_s, facts_.designer);
  add(u"License"_s, facts_.license);
  add(u"Copyright"_s, facts_.copyright);
  return rows;
}

QVariantList FontDocument::faces() const {
  QVariantList options;
  if (faces_.size() < 2) return options;
  for (qsizetype i = 0; i < faces_.size(); ++i)
    options.append(option(i, faces_[i]));
  return options;
}

void FontDocument::setFace(const QString& index) {
  const int wanted = index.toInt();
  if (wanted == index_ || wanted < 0 || wanted >= faces_.size()) return;
  index_ = wanted;
  open(JobPriority::kInteractive);
}

QVariantList FontDocument::axes() const {
  QVariantList all;
  for (const FontAxis& axis : facts_.axes) {
    all.append(QVariantMap{
        {u"name"_s, axis.name}, {u"least"_s, axis.least}, {u"most"_s, axis.most}, {u"usual"_s, axis.usual}});
  }
  return all;
}

void FontDocument::setPlace(int axis, double place) {
  if (axis < 0 || axis >= places_.size() || places_[axis] == place) return;
  places_[axis] = place;
  rest_.start();
  Q_EMIT lookChanged();
}

QVariantList FontDocument::instances() const {
  QVariantList options;
  for (std::size_t i = 0; i < facts_.instances.size(); ++i)
    options.append(option(static_cast<qsizetype>(i), facts_.instances[i].name));
  return options;
}

QString FontDocument::instance() const {
  for (std::size_t i = 0; i < facts_.instances.size(); ++i) {
    if (std::ranges::equal(facts_.instances[i].axes, places_)) return QString::number(i);
  }
  return {};
}

void FontDocument::setInstance(const QString& index) {
  bool isNumber = false;
  const std::size_t wanted = index.toULong(&isNumber);
  if (!isNumber || wanted >= facts_.instances.size()) return;
  const std::vector<double>& axes = facts_.instances[wanted].axes;
  places_ = {axes.begin(), axes.end()};
  rest_.start();
  Q_EMIT lookChanged();
}

}  // namespace peek
