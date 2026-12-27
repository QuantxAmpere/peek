#include "viewers/gcode/GcodeDocument.hpp"

#include <QFileInfo>
#include <algorithm>
#include <cmath>
#include <optional>

#include "core/Format.hpp"
#include "theme/Theme.hpp"
#include "viewers/gcode/GcodeParser.hpp"
#include "viewers/gcode/GcodeSketch.hpp"
#include "viewers/gcode/LineTypes.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

bool isGcode(const FileInfo& info) {
  const QString name = info.name().toLower();
  if (name.endsWith(u".gcode.3mf"_s)) return info.head.startsWith("PK");
  const QString suffix = QFileInfo(name).suffix();
  if (suffix != u"gcode" && suffix != u"gco" && suffix != u"g" && suffix != u"nc") return false;
  if (info.head.contains('\0')) return false;
  if (suffix == u"gcode") return true;
  // Other programs use these endings as well.
  return std::ranges::any_of(info.head.split('\n'), [](const QByteArray& line) {
    const QByteArray start = line.trimmed().first(std::min<qsizetype>(2, line.trimmed().size()));
    return start.size() == 2 && (start[0] == 'G' || start[0] == 'M' || start[0] == 'N') && start[1] >= '0' &&
           start[1] <= '9';
  });
}

// "2h 51m", "4m 12s"
QString duration(double seconds) {
  const auto all = static_cast<qint64>(std::llround(seconds));
  const qint64 days = all / 86400;
  const qint64 hours = all / 3600 % 24;
  const qint64 minutes = all / 60 % 60;
  if (days > 0) return u"%1d %2h"_s.arg(days).arg(hours);
  if (hours > 0) return u"%1h %2m"_s.arg(hours).arg(minutes);
  if (minutes > 0) return u"%1m %2s"_s.arg(minutes).arg(all % 60);
  return u"%1s"_s.arg(all);
}

QString shortNumber(double value) {
  const int large = value >= 100 ? 0 : 1;
  QString text = QString::number(value, 'f', value >= 10 ? large : 2);
  while (text.contains(u'.') && text.endsWith(u'0'))
    text.chop(1);
  if (text.endsWith(u'.')) text.chop(1);
  return text;
}

QVariantMap fact(const QString& label, const QString& value) {
  return {{u"label"_s, label}, {u"value"_s, value}};
}

}  // namespace

// What the job hands over: at first the comments, then the model again and again.
struct GcodeDocument::Update {
  std::optional<Error> error;
  std::shared_ptr<const GcodeModel> model;
  std::optional<GcodeComments> comments;
  Bounds guess;
  QStringList plates;
  QString plate;
  double progress = 0;
};

const ViewerType GcodeDocument::kType = {
    .name = "gcode",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Gcode/GcodeView.qml"_s),
    // More than for meshes, because of .gcode.3mf.
    .match =
        [](const FileInfo& info) {
          return info.isLocal() && info.isRegular() && info.stat.stx_size > 0 && isGcode(info) ? 30 : 0;
        },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      return std::make_unique<GcodeDocument>(info, context);
    },
    .preload = Preload::kAfterPause,
    .keys = KeyGroup::kGcode,
    .warmUp = ":/qt/qml/Peek/Viewers/Gcode/warmup.gcode",
};

GcodeDocument::GcodeDocument(const FileInfo& info, const Context& context)
    : Document(info), jobs_(context.jobs) {
  setFacts(formatSize(info.stat.stx_size));
}

void GcodeDocument::load(JobPriority priority) {
  read(priority);
}

void GcodeDocument::activate() {
  reading_.setPriority(JobPriority::kInteractive);
}

void GcodeDocument::read(JobPriority priority) {
  coloring_.cancel();
  reading_ = jobs_.run(
      priority, this,
      [path = info().path, plate = plate_](const std::stop_token& stop, Emitter<Update>& emit) {
        Result<GcodeFile> file = GcodeFile::read(path, plate, stop);
        if (!file)
          return Update{
              .error = file.error(), .model = {}, .comments = {}, .guess = {}, .plates = {}, .plate = {}};
        const GcodeComments comments = GcodeComments::read(file->text);
        emit({.error = {},
              .model = {},
              .comments = comments,
              .guess = guessBounds(file->text),
              .plates = file->plates,
              .plate = file->plate});

        GcodeParser parser(file->text, comments, stop);
        Result<GcodeModel> model = parser.parse([&](const GcodeModel& part, double progress) {
          emit({.error = {},
                .model = std::make_shared<const GcodeModel>(part),
                .comments = {},
                .guess = {},
                .plates = {},
                .plate = {},
                .progress = progress});
        });
        if (!model)
          return Update{
              .error = model.error(), .model = {}, .comments = {}, .guess = {}, .plates = {}, .plate = {}};
        file->text = {};
        if (model->lines > kManyLines) addSketch(*model, stop);
        return Update{.error = {},
                      .model = std::make_shared<const GcodeModel>(*std::move(model)),
                      .comments = {},
                      .guess = {},
                      .plates = {},
                      .plate = {},
                      .progress = 1};
      },
      [this](Update update) { take(std::move(update)); });
}

void GcodeDocument::take(Update update) {
  if (update.error) {
    if (update.error->kind != Error::Kind::kCancelled) fail(*update.error);
    return;
  }
  if (update.comments) {
    comments_ = *std::move(update.comments);
    guess_ = update.guess;
    plates_ = update.plates;
    plate_ = update.plate;
    makeDetails();
    Q_EMIT loaded();
    return;
  }
  model_ = std::move(update.model);
  progress_ = update.progress;
  if (model_->isDone) {
    makeDetails();
    Q_EMIT loaded();
  }
  Q_EMIT grown();
  // The first lines are something to look at already.
  setStage(model_->isDone ? Stage::kReady : Stage::kPartial);
}

void GcodeDocument::setPlate(const QString& plate) {
  if (plate == plate_ || !plates_.contains(plate)) return;
  plate_ = plate;
  model_ = nullptr;
  look_ = nullptr;
  modeBefore_ = mode_ = GcodeColorMode::kType;
  progress_ = 0;
  Q_EMIT colorModeChanged();
  Q_EMIT lookChanged();
  Q_EMIT grown();
  read(JobPriority::kInteractive);
}

double GcodeDocument::timeScale() const {
  if (!isComplete() || comments_.seconds <= 0 || model_->seconds <= 0) return 1;
  return comments_.seconds / static_cast<double>(model_->seconds);
}

const Bounds& GcodeDocument::bounds() const {
  return isComplete() ? model_->bounds : guess_;
}

void GcodeDocument::makeDetails() {
  details_.clear();
  double seconds = comments_.seconds;
  if (seconds <= 0 && isComplete()) seconds = static_cast<double>(model_->seconds);
  if (seconds > 0) details_.append(fact(u"Time"_s, duration(seconds)));
  double millimeters = comments_.millimeters;
  if (millimeters <= 0 && isComplete())
    millimeters =
        model_->volume / (comments_.filamentDiameter * comments_.filamentDiameter * std::numbers::pi / 4);
  QStringList filament;
  if (comments_.grams > 0) filament.append(shortNumber(comments_.grams) + u" g"_s);
  if (millimeters > 1) filament.append(shortNumber(millimeters / 1000) + u" m"_s);
  if (!filament.isEmpty()) details_.append(fact(u"Filament"_s, filament.join(u" · "_s)));
  if (comments_.cost > 0) details_.append(fact(u"Cost"_s, QString::number(comments_.cost, 'f', 2)));
  if (isComplete()) {
    const QVector3D size = model_->bounds.size();
    details_.append(fact(u"Size"_s, u"%1 × %2 × %3 mm"_s.arg(shortNumber(static_cast<double>(size.x())),
                                                             shortNumber(static_cast<double>(size.y())),
                                                             shortNumber(static_cast<double>(size.z())))));
    if (layers() > 1) details_.append(fact(u"Layers"_s, formatCount(model_->layers.size())));
    details_.append(fact(u"Lines"_s, formatCount(static_cast<std::uint64_t>(model_->lines))));
  }
  if (!comments_.slicer.isEmpty()) details_.append(fact(u"Slicer"_s, comments_.slicer));

  QString facts = formatSize(info().stat.stx_size);
  if (layers() > 1) facts = formatCount(model_->layers.size()) + u" layers · "_s + facts;
  if (seconds > 0) facts = duration(seconds) + u" · "_s + facts;
  setFacts(facts);
}

QVariantList GcodeDocument::types() const {
  if (!isComplete()) return {};
  std::vector<std::size_t> order;
  double longest = 0;
  double all = 0;
  for (std::size_t i = 0; i < model_->shares.size(); ++i) {
    if (model_->shares[i].lines == 0) continue;
    order.push_back(i);
    longest = std::max(longest, model_->shares[i].seconds);
    all += model_->shares[i].seconds;
  }
  std::ranges::stable_sort(order, std::greater(), [&](std::size_t i) { return model_->shares[i].seconds; });
  QVariantList types;
  for (const std::size_t i : order) {
    const double seconds = model_->shares[i].seconds;
    types.append(QVariantMap{{u"type"_s, static_cast<int>(i)},
                             {u"name"_s, lineTypeName(static_cast<LineType>(i))},
                             {u"time"_s, duration(seconds * timeScale())},
                             {u"percent"_s, u"%1 %"_s.arg(std::lround(all > 0 ? seconds / all * 100 : 0))},
                             {u"share"_s, longest > 0 ? seconds / longest : 0}});
  }
  return types;
}

QVariantList GcodeDocument::colorModes() const {
  if (!isComplete()) return {};
  QVariantList modes;
  for (int i = 0; i < kGcodeColorModes; ++i) {
    const auto mode = static_cast<GcodeColorMode>(i);
    if (mode == GcodeColorMode::kTool && model_->tools < 2 && comments_.filaments.empty()) continue;
    if (mode == GcodeColorMode::kLayerTime && layers() < 2) continue;
    modes.append(QVariantMap{{u"value"_s, QString::number(i)}, {u"label"_s, colorModeName(mode)}});
  }
  return modes;
}

void GcodeDocument::setColorMode(int mode) {
  if (!isComplete() || mode < 0 || mode >= kGcodeColorModes || mode == colorMode()) return;
  const GcodeColorMode before = mode_;
  mode_ = static_cast<GcodeColorMode>(mode);
  Q_EMIT colorModeChanged();
  coloring_ = jobs_.run(
      JobPriority::kInteractive, this,
      [model = model_, before, now = mode_](const std::stop_token& stop) {
        return std::make_shared<const GcodeLook>(GcodeLook::make(*model, before, now, stop));
      },
      [this, before](std::shared_ptr<const GcodeLook> look) {
        modeBefore_ = before;
        look_ = std::move(look);
        Q_EMIT lookChanged();
      });
}

QVariantMap GcodeDocument::legend() const {
  if (!look_ || mode_ == GcodeColorMode::kType || mode_ == GcodeColorMode::kTool) return {};
  const QString unit = u' ' + colorModeUnit(mode_);
  const double scale = mode_ == GcodeColorMode::kLayerTime ? timeScale() : 1;
  const auto label = [&](float value) -> QString {
    return shortNumber(static_cast<double>(value) * scale) + unit;
  };
  return {{u"low"_s, label(look_->low)}, {u"high"_s, label(look_->high)}};
}

QVariantList GcodeDocument::plates() const {
  QVariantList plates;
  if (plates_.size() < 2) return plates;
  // "Metadata/plate_2.gcode"
  for (const QString& name : plates_)
    plates.append(
        QVariantMap{{u"value"_s, name},
                    {u"label"_s, QFileInfo(name).completeBaseName().replace(u"plate_"_s, u"Plate "_s)}});
  return plates;
}

QString GcodeDocument::heightAt(int layer) const {
  if (layer < 0 || layer >= layers()) return {};
  return QString::number(static_cast<double>(model_->layers[static_cast<std::size_t>(layer)].z), 'f', 2) +
         u" mm"_s;
}

QString GcodeDocument::timeAt(double seconds) const {
  const auto all = static_cast<qint64>(std::max(0.0, seconds * timeScale()));
  return u"%1:%2:%3"_s.arg(all / 3600)
      .arg(all / 60 % 60, 2, 10, QLatin1Char('0'))
      .arg(all % 60, 2, 10, QLatin1Char('0'));
}

qint64 GcodeDocument::memoryCost() const {
  if (!model_) return 0;
  // Four bytes per line for the colors.
  return model_->memoryCost() + (look_ ? model_->lines * 4 : 0);
}

}  // namespace peek
