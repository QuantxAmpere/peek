#pragma once

#include <QVariantList>
#include <memory>

#include "core/WorkerProcess.hpp"
#include "mesh/MeshFile.hpp"
#include "scene/MeshSource.hpp"
#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"

namespace peek {

// A mesh. STL is read right here; for all other formats peek-worker converts it once, and the cache keeps the
// result.
class MeshDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(peek::MeshSource* source READ source CONSTANT)
  Q_PROPERTY(QVariantList details READ details NOTIFY loaded)  // {label, value}
  Q_PROPERTY(QString gridStep READ gridStep NOTIFY loaded)

 public:
  static const ViewerType kType;

  MeshDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;
  qint64 memoryCost() const override;

  MeshSource* source() { return &source_; }

  QVariantList details() const { return details_; }

  QString gridStep() const;

 Q_SIGNALS:
  void loaded();

 protected:
  // It was not converted before.
  virtual void convert(const QString& output);

  // `part` is where the worker writes to until it is done.
  virtual void workerSaid(const QJsonObject& /*message*/, const QString& /*part*/) {}

  // The result, or why there is none.
  virtual void take(Result<Mesh> mesh);

  void startWorker(const QString& job, const QString& output);
  static QString lengthInWords(double millimeters);

  JobPool& jobs() { return jobs_; }

 private:
  JobPool& jobs_;
  const DiskCache& cache_;
  JobPriority priority_ = JobPriority::kInteractive;
  MeshSource source_{this};  // with a parent, or a script could think that it owns it
  QVariantList details_;
  std::unique_ptr<WorkerProcess> worker_;
  Job reading_;
};

}  // namespace peek
