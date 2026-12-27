#include "viewers/mesh/MeshDocument.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <cmath>
#include <cstdio>

#include "core/Format.hpp"
#include "mesh/StlReader.hpp"
#include "scene/Scene.hpp"
#include "viewers/mesh/StepDocument.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

const QString kStl = u"stl"_s;

// The formats have no types that all systems agree on, so their names decide. Whether the content can be
// that: files of other programs have the same endings.
bool isMesh(const FileInfo& info) {
  using Check = bool (*)(const QByteArray&);
  constexpr Check kAny = [](const QByteArray&) { return true; };
  constexpr Check kText = [](const QByteArray& head) { return !head.contains('\0'); };
  constexpr Check kZip = [](const QByteArray& head) { return head.startsWith("PK"); };
  static const QHash<QString, Check> kFormats = {
      {kStl, kAny},
      {u"obj"_s, kText},
      {u"ply"_s, [](const QByteArray& head) { return head.startsWith("ply"); }},
      {u"3mf"_s, kZip},
      {u"gltf"_s, kText},
      {u"glb"_s, [](const QByteArray& head) { return head.startsWith("glTF"); }},
      {u"fbx"_s,
       [](const QByteArray& head) { return head.startsWith("Kaydara FBX") || head.contains("FBX"); }},
      {u"dae"_s, [](const QByteArray& head) { return head.contains("<COLLADA"); }},
      {u"off"_s,
       [](const QByteArray& head) {
         return head.first(std::min<qsizetype>(head.size(), 8)).contains("OFF");
       }},
      {u"amf"_s, [](const QByteArray& head) { return head.startsWith("PK") || head.contains("<amf"); }},
  };
  const Check check = kFormats.value(QFileInfo(info.name()).suffix().toLower());
  return check != nullptr && check(info.head);
}

// "12.5", with at most two decimals, three for small ones.
QString length(double value) {
  QString text = QString::number(value, 'f', std::abs(value) < 1 ? 3 : 2);
  while (text.endsWith(u'0'))
    text.chop(1);
  if (text.endsWith(u'.')) text.chop(1);
  return text;
}

QString volume(double cubicMillimeters) {
  if (cubicMillimeters < 1000) return length(cubicMillimeters) + u" mm³"_s;
  return length(cubicMillimeters / 1000) + u" cm³"_s;
}

QString area(double squareMillimeters) {
  if (squareMillimeters < 100) return length(squareMillimeters) + u" mm²"_s;
  return length(squareMillimeters / 100) + u" cm²"_s;
}

QVariantMap fact(const QString& label, const QString& value) {
  return {{u"label"_s, label}, {u"value"_s, value}};
}

}  // namespace

const ViewerType MeshDocument::kType = {
    .name = "mesh",
    .qml = QUrl(u"qrc:/qt/qml/Peek/Viewers/Mesh/MeshView.qml"_s),
    // More than for JSON, code and archives, which some of them are inside.
    .match =
        [](const FileInfo& info) {
          return info.isLocal() && info.isRegular() && info.stat.stx_size > 0 &&
                         (isMesh(info) || StepDocument::fits(info))
                     ? 20
                     : 0;
        },
    .create = [](const FileInfo& info, const Context& context) -> std::unique_ptr<Document> {
      if (StepDocument::fits(info)) return std::make_unique<StepDocument>(info, context);
      return std::make_unique<MeshDocument>(info, context);
    },
    .preload = Preload::kAfterPause,
    .keys = KeyGroup::kModel,
    .warmUp = ":/qt/qml/Peek/Viewers/Mesh/warmup.stl",
};

MeshDocument::MeshDocument(const FileInfo& info, const Context& context)
    : Document(info), jobs_(context.jobs), cache_(context.cache) {
  setFacts(formatSize(info.stat.stx_size));
}

void MeshDocument::load(JobPriority priority) {
  priority_ = priority;
  if (QFileInfo(name()).suffix().toLower() == kStl) {
    reading_ = jobs_.run(
        priority, this, [path = info().path](const std::stop_token& stop) { return readStl(path, stop); },
        [this](Result<Mesh> mesh) { take(std::move(mesh)); });
    return;
  }

  // First look whether it was converted before.
  struct Found {
    QString output;
    Result<Mesh> mesh;
  };

  reading_ = jobs_.run(
      priority, this,
      [&cache = cache_, info = info()](const std::stop_token&) {
        const QString output = cache.path(u"mesh"_s, info, MeshFile::kVersion);
        QDir().mkpath(QFileInfo(output).path());
        if (!DiskCache::use(output)) return Found{.output = output, .mesh = std::unexpected(Error{})};
        return Found{.output = output, .mesh = MeshFile::open(output)};
      },
      [this](Found found) {
        if (found.mesh) {
          take(std::move(found.mesh));
        } else {
          convert(found.output);
        }
      });
}

void MeshDocument::activate() {
  priority_ = JobPriority::kInteractive;
  reading_.setPriority(priority_);
}

void MeshDocument::convert(const QString& output) {
  startWorker(u"mesh"_s, output);
}

void MeshDocument::startWorker(const QString& job, const QString& output) {
  worker_ = std::make_unique<WorkerProcess>();
  // It gets its name when it is complete.
  const QString part = output + u".part"_s;
  connect(worker_.get(), &WorkerProcess::finished, this,
          [this, output, part](const std::optional<Error>& error) {
            worker_.release()->deleteLater();
            if (error) {
              fail(*error);
              return;
            }
            reading_ = jobs_.run(
                priority_, this,
                [output, part](const std::stop_token&) {
                  // Replaces what is there, unlike QFile::rename().
                  std::rename(QFile::encodeName(part).constData(), QFile::encodeName(output).constData());
                  return MeshFile::open(output);
                },
                [this](Result<Mesh> mesh) { take(std::move(mesh)); });
          });
  connect(worker_.get(), &WorkerProcess::message, this,
          [this, part](const QJsonObject& message) { workerSaid(message, part); });
  worker_->start(job, info().uri, part);
}

void MeshDocument::take(Result<Mesh> mesh) {
  if (!mesh) {
    fail(mesh.error());
    return;
  }
  const auto shared = std::make_shared<const Mesh>(*std::move(mesh));
  const QVector3D size = shared->bounds.size();
  details_ = {fact(u"Size"_s, length(static_cast<double>(size.x())) + u" × "_s +
                                  length(static_cast<double>(size.y())) + u" × "_s +
                                  length(static_cast<double>(size.z())) + u" mm"_s)};
  // The volume of something with holes does not mean anything.
  if (shared->isClosed) details_.append(fact(u"Volume"_s, volume(shared->volume)));
  details_.append(fact(u"Surface"_s, area(shared->surface)));
  if (!shared->faces.empty())
    details_.append(fact(u"Faces"_s, formatCount(static_cast<std::uint64_t>(shared->faces.size()))));
  details_.append(fact(u"Triangles"_s, formatCount(static_cast<std::uint64_t>(shared->triangles()))));
  if (shared->parts > 1)
    details_.append(fact(u"Parts"_s, formatCount(static_cast<std::uint64_t>(shared->parts))));
  if (!shared->isClosed) details_.append(fact(u"Mesh"_s, u"Not closed"_s));
  setFacts(formatCount(static_cast<std::uint64_t>(shared->triangles())) + u" triangles · "_s +
           formatSize(info().stat.stx_size));
  source_.setMesh(shared);
  Q_EMIT loaded();
  setStage(Stage::kReady);
}

QString MeshDocument::lengthInWords(double millimeters) {
  return length(millimeters);
}

QString MeshDocument::gridStep() const {
  if (!source_.mesh()) return {};
  const auto step = static_cast<double>(peek::gridStep(source_.mesh()->bounds));
  return length(step) + u" mm"_s;
}

qint64 MeshDocument::memoryCost() const {
  return source_.mesh() ? source_.mesh()->memoryCost() : 0;
}

}  // namespace peek
