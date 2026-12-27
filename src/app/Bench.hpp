#pragma once

#include <QByteArray>
#include <QByteArrayList>
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <vector>

#include "app/Daemon.hpp"

namespace peek {

// `peek --bench <name> <file>`: does the same thing with a file every time, and prints how even the frames
// were.
class Bench : public QObject {
  Q_OBJECT

 public:
  static QByteArrayList names() { return {"image-zoom"}; }

  Bench(Daemon& daemon, QByteArray uri);

  void start();

 private:
  void waitForContent();
  void step();
  void finish();

  Daemon& daemon_;
  QByteArray uri_;
  QTimer timer_;
  QElapsedTimer sinceStart_;
  QElapsedTimer sinceFrame_;
  std::vector<double> frames_;  // milliseconds between two of them
  double loadedAfter_ = 0;
  int steps_ = 0;
  bool isMeasuring_ = false;
};

}  // namespace peek
