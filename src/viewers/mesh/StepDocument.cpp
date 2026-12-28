#include "viewers/mesh/StepDocument.hpp"

#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <chrono>

#include "mesh/MeshProbe.hpp"
#include "viewers/mesh/NearestEdge.hpp"
#include "viewers/mesh/StepPoints.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

bool isStep(const QByteArray& head) {
  return head.contains("ISO-10303-21");
}

// The points of a model that was converted before, for the way it builds itself up. They must not keep it waiting.
constexpr auto kScan = std::chrono::milliseconds(50);

Cloud cloudOf(const QByteArray& path, const Mesh& mesh, const std::stop_token& stop) {
  std::stop_source enough;
  const std::stop_callback stopped(stop, [&enough] { enough.request_stop(); });
  QElapsedTimer time;
  time.start();
  MeshSource::Clouds clouds;
  StepPoints::scan(path, enough.get_token(), [&](Cloud cloud) {
    clouds.push_back(std::make_shared<const Cloud>(std::move(cloud)));
    if (time.durationElapsed() > kScan) enough.request_stop();
  });
  return NearestEdge::settle(clouds, mesh.edges, stop);
}

MeshFile::Block blockIn(const QJsonValue& value) {
  const QJsonArray numbers = value.toArray();
  return {.offset = numbers.at(0).toInteger(), .size = numbers.at(1).toInteger()};
}

}  // namespace

bool StepDocument::fits(const FileInfo& info) {
  const QString suffix = QFileInfo(info.name()).suffix().toLower();
  if (suffix == "step"_L1 || suffix == "stp"_L1) return isStep(info.head);
  // The 73rd character of the first line says that it belongs to the start.
  if (suffix == "iges"_L1 || suffix == "igs"_L1) return info.head.size() > 72 && info.head[72] == 'S';
  return suffix == "brep"_L1 && info.head.contains("CASCADE Topology");
}

void StepDocument::convert(const QString& output) {
  if (isStep(info().head)) {
    scanning_ = jobs().run(
        JobPriority::kInteractive, this,
        [path = info().path](const std::stop_token& stop, Emitter<Cloud>& emit) {
          StepPoints::scan(path, stop, [&emit](Cloud cloud) { emit(std::move(cloud)); });
          return Cloud();
        },
        [this](Cloud cloud) {
          if (cloud.points.empty() || source()->hasEdges()) return;
          source()->addCloud(std::move(cloud));
          if (stage() == Stage::kLoading) setStage(Stage::kPartial);
        });
  }
  startWorker(u"step"_s, output);
}

void StepDocument::workerSaid(const QJsonObject& message, const QString& part) {
  stream_ = part + u".stream"_s;
  if (message.contains("progress"_L1)) {
    progress_ = message.value("progress"_L1).toDouble();
    Q_EMIT progressChanged();
  }
  if (message.contains("edges"_L1)) open(stream_, blockIn(message.value("edges"_L1)), true);
  if (message.contains("faces"_L1)) open(stream_, blockIn(message.value("faces"_L1)), false);
}

void StepDocument::open(const QString& path, const MeshFile::Block& block, bool isEdges) {
  ++unopened_;
  openings_.push_back(jobs().run(
      JobPriority::kInteractive, this, [path, block](const std::stop_token&) { return MeshFile::open(path, block); },
      [this, isEdges](Result<Mesh> mesh) {
        --unopened_;
        if (mesh) {
          auto shared = std::make_shared<const Mesh>(*std::move(mesh));
          if (isEdges) {
            scanning_.cancel();
            source()->setEdges(std::move(shared));
            settle();
          } else {
            source()->addGroup(std::move(shared));
          }
          if (stage() == Stage::kLoading) setStage(Stage::kPartial);
        }
        if (waiting_ && unopened_ == 0) take(*std::exchange(waiting_, std::nullopt));
      }));
}

void StepDocument::settle() {
  if (!source()->hasCloud()) return;
  settling_ = jobs().run(
      JobPriority::kInteractive, this, [clouds = source()->clouds(), edges = source()->edges()](const std::stop_token& stop) { return NearestEdge::settle(clouds, edges->edges, stop); },
      [this](Cloud cloud) { source()->settleCloud(std::move(cloud)); });
}

void StepDocument::traceEdges(Mesh mesh) {
  struct Traced {
    Mesh mesh;
    Cloud cloud;
  };

  tracing_ = jobs().run(
      JobPriority::kInteractive, this,
      [path = info().path, mesh = std::make_shared<Mesh>(std::move(mesh))](const std::stop_token& stop) {
        Cloud cloud = cloudOf(path, *mesh, stop);
        return Traced{.mesh = std::move(*mesh), .cloud = std::move(cloud)};
      },
      [this](Traced traced) {
        if (!traced.cloud.points.empty()) source()->settleCloud(std::move(traced.cloud));
        MeshDocument::take(std::move(traced.mesh));
      });
}

void StepDocument::take(Result<Mesh> mesh) {
  if (mesh && stage() == Stage::kLoading && stream_.isEmpty() && !mesh->edges.empty() && isStep(info().head)) {
    traceEdges(*std::move(mesh));
    return;
  }
  if (mesh && unopened_ > 0) {
    waiting_ = *std::move(mesh);
    return;
  }
  if (!stream_.isEmpty()) {
    // What was opened of it stays.
    removing_ = jobs().run(JobPriority::kPreload, this, [path = stream_](const std::stop_token&) { return QFile::remove(path); }, [](bool) {});
  }
  MeshDocument::take(std::move(mesh));
}

void StepDocument::probe(QVector3D eye, QVector3D direction, double reach) {
  if (!source()->mesh()) return;
  probing_ = jobs().run(
      JobPriority::kInteractive, this,
      [mesh = source()->mesh(), eye, direction, reach = static_cast<float>(reach)](const std::stop_token&) {
        if (reach > 0) {
          if (const auto edge = edgeAt(*mesh, eye, direction, reach)) return *edge;
        }
        const auto face = faceAt(*mesh, eye, direction);
        return MeshEdge{.diameter = face ? face->diameter : 0};
      },
      [this](const MeshEdge& found) {
        QStringList facts;
        if (found.diameter > 0) facts.append(u"⌀ "_s + lengthInWords(static_cast<double>(found.diameter)) + u" mm"_s);
        if (found.length > 0) facts.append(u"Length "_s + lengthInWords(static_cast<double>(found.length)) + u" mm"_s);
        setProbed(facts.join(u" · "_s));
      });
}

void StepDocument::stopProbing() {
  probing_.cancel();
  setProbed({});
}

void StepDocument::setProbed(const QString& text) {
  if (probed_ == text) return;
  probed_ = text;
  Q_EMIT probedChanged();
}

}  // namespace peek
