#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QVector3D>

#include "blocks/FrameClock.hpp"
#include "viewers/gcode/GcodeDocument.hpp"

namespace peek {

// Which moment of the print is shown. Everything follows from its time: what is there already, the layer, and
// where the nozzle is.
class GcodePlayer : public QObject {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(QQuickItem* item READ item WRITE setItem NOTIFY itemChanged)  // whose frames drive it
  Q_PROPERTY(peek::GcodeDocument* gcode READ gcode WRITE setGcode NOTIFY gcodeChanged)
  Q_PROPERTY(bool animated MEMBER isAnimated_ NOTIFY itemChanged)
  Q_PROPERTY(double time READ time NOTIFY changed)
  Q_PROPERTY(int layer READ layer WRITE setLayer NOTIFY changed)           // the upper one that is shown, from 0
  Q_PROPERTY(int lowest READ lowest WRITE setLowest NOTIFY lowestChanged)  // the lower one
  Q_PROPERTY(double part READ part WRITE setPart NOTIFY changed)           // how much of the upper one is done, 0 to 1
  Q_PROPERTY(bool atEnd READ isAtEnd NOTIFY changed)
  Q_PROPERTY(bool playing READ isPlaying NOTIFY playingChanged)
  Q_PROPERTY(bool building READ isBuilding NOTIFY playingChanged)
  Q_PROPERTY(double rate READ rate WRITE setRate NOTIFY rateChanged)  // times real time; 0: all of it in half a minute

 public:
  static constexpr double kBuilding = 1.2;  // seconds that it takes to build itself
  static constexpr double kWhole = 30;      // and to play all of it at rate 0
  static constexpr double kCooling = 1.5;   // until a line has its own color

  explicit GcodePlayer(QObject* parent = nullptr);

  QQuickItem* item() const { return clock_.item(); }

  void setItem(QQuickItem* item);

  GcodeDocument* gcode() const { return gcode_; }

  void setGcode(GcodeDocument* gcode);

  double time() const { return time_; }

  int layer() const;
  void setLayer(int layer);

  int lowest() const { return lowest_; }

  void setLowest(int layer);
  double part() const;
  void setPart(double part);
  bool isAtEnd() const;

  bool isPlaying() const { return isPlaying_; }

  bool isBuilding() const { return isBuilding_; }

  double rate() const { return rate_; }

  void setRate(double rate);

  // Seconds of the print per real second.
  double speed() const;

  // How long ago, in real seconds, something was laid that is as old as `time()`. Lines glow while they are
  // young.
  double cooled() const { return cooled_; }

  Q_INVOKABLE void toggle();
  Q_INVOKABLE void stepMove(int count);
  Q_INVOKABLE void replay();  // builds itself again, up to where it is now
  Q_INVOKABLE void finish();  // all of it, at once

  // The end of the last line or move; nothing if there is none yet.
  std::optional<QVector3D> nozzle() const;

  void advance(double seconds);

 Q_SIGNALS:
  void itemChanged();
  void gcodeChanged();
  void changed();
  void playingChanged();
  void rateChanged();
  void lowestChanged();

 private:
  const GcodeModel* model() const { return gcode_ && gcode_->model() ? gcode_->model().get() : nullptr; }

  void grow();
  void show(double time);
  void setPlaying(bool isPlaying);

  FrameClock clock_;
  QPointer<GcodeDocument> gcode_;
  bool isAnimated_ = true;
  double time_ = 0;
  double built_ = 0;             // seconds since it began to build itself
  std::optional<double> until_;  // what it builds itself up to; nothing for all of it
  bool isBuilding_ = false;
  bool isPlaying_ = false;
  double rate_ = 0;
  double cooled_ = 100;
  int lowest_ = 0;
};

}  // namespace peek
