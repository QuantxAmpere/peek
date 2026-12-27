#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <atomic>
#include <vector>

#include "app/BenchScript.hpp"
#include "app/Daemon.hpp"
#include "blocks/TileSurface.hpp"

namespace peek {

// `peek --bench <name> <file>`: does the same thing with a file every time, and prints how even the frames
// were and how soon the picture was sharp.
class Bench : public QObject {
  Q_OBJECT

 public:
  Bench(Daemon& daemon, const QByteArray& name, QByteArray uri);

  void start();

 private:
  void waitForContent();
  void measure();
  void watchSurface();
  void step();
  void drag(const BenchStep& step);
  void letGo();
  void rest();
  void finish();
  void addFrameTimes(QJsonObject& result);

  double now() const { return static_cast<double>(sinceStart_.nsecsElapsed()) / 1e6; }

  Daemon& daemon_;
  QByteArray uri_;
  std::vector<BenchStep> script_;
  std::size_t at_ = 0;
  int done_ = 0;  // of the step
  bool isDragging_ = false;
  QPointF draggedTo_;
  QTimer timer_;
  QElapsedTimer sinceStart_;
  double loadedAfter_ = 0;

  std::atomic<bool> isMeasuring_ = false;
  QElapsedTimer sinceFrame_;
  std::vector<double> frames_;  // milliseconds between two of them

  QPointer<TileSurface> surface_;
  double movedAt_ = 0;
  double sharpAt_ = 0;
  double restingSince_ = 0;
  double blankSince_ = -1;
  double blank_ = 0;  // milliseconds in which something visible had no picture
  std::vector<double> sharpAfter_;
};

}  // namespace peek
