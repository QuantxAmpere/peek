#pragma once

#include <vector>

#include "viewers/mesh/MeshDocument.hpp"

namespace peek {

// A CAD model: STEP, IGES or BREP. Making a mesh of it takes a moment, so it shows what is known until then:
// the points in the file, then the edges, then face after face.
class StepDocument : public MeshDocument {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(double progress READ progress NOTIFY progressChanged)  // 0 to 1
  Q_PROPERTY(QString probed READ probed NOTIFY probedChanged)       // about the edge or face under the pointer

 public:
  using MeshDocument::MeshDocument;

  static bool fits(const FileInfo& info);

  double progress() const { return progress_; }

  QString probed() const { return probed_; }

  // What is there, seen from `eye`? An edge counts if it is not further away than `reach`, as in edgeAt(); 0: only faces.
  Q_INVOKABLE void probe(QVector3D eye, QVector3D direction, double reach);
  Q_INVOKABLE void stopProbing();

 Q_SIGNALS:
  void progressChanged();
  void probedChanged();

 protected:
  void convert(const QString& output) override;
  void workerSaid(const QJsonObject& message, const QString& part) override;
  void take(Result<Mesh> mesh) override;

 private:
  void open(const QString& path, const MeshFile::Block& block, bool isEdges);
  void settle();
  void traceEdges(Mesh mesh);
  void setProbed(const QString& text);

  double progress_ = 0;
  Job scanning_;
  Job settling_;
  Job tracing_;
  std::vector<Job> openings_;
  int unopened_ = 0;
  std::optional<Mesh> waiting_;  // finished, while some of its groups are still being opened
  QString stream_;
  Job removing_;
  Job probing_;
  QString probed_;
};

}  // namespace peek
