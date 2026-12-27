#include "viewers/mesh/StepDocument.hpp"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>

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
      JobPriority::kInteractive, this,
      [path, block](const std::stop_token&) { return MeshFile::open(path, block); },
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
      JobPriority::kInteractive, this,
      [clouds = source()->clouds(), edges = source()->edges()](const std::stop_token& stop) {
        return NearestEdge::settle(clouds, edges->edges, stop);
      },
      [this](Cloud cloud) { source()->settleCloud(std::move(cloud)); });
}

void StepDocument::take(Result<Mesh> mesh) {
  if (mesh && unopened_ > 0) {
    waiting_ = *std::move(mesh);
    return;
  }
  if (!stream_.isEmpty()) {
    // What was opened of it stays.
    removing_ = jobs().run(
        JobPriority::kPreload, this, [path = stream_](const std::stop_token&) { return QFile::remove(path); },
        [](bool) {});
  }
  MeshDocument::take(std::move(mesh));
}

void StepDocument::probe(QVector3D eye, QVector3D direction) {
  if (!source()->mesh()) return;
  probing_ = jobs().run(
      JobPriority::kInteractive, this,
      [mesh = source()->mesh(), eye, direction](const std::stop_token&) {
        const auto face = faceAt(*mesh, eye, direction);
        return face ? face->diameter : 0;
      },
      [this](float diameter) {
        setProbed(diameter > 0 ? u"⌀ "_s + lengthInWords(static_cast<double>(diameter)) + u" mm"_s
                               : QString());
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
