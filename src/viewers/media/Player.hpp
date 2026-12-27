#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QColor>
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <memory>

#include "session/ViewerRegistry.hpp"
#include "viewers/media/Latest.hpp"
#include "viewers/media/PictureMaker.hpp"

struct mpv_handle;
struct mpv_event;
struct mpv_event_property;

namespace peek {

// Plays one file at a time with mpv. There is one for the life of the daemon, because creating it is slow.
// Only calls that do not wait for mpv are made here: mpv may be waiting for the picture to be drawn.
class Player : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Comes from the document")
  Q_PROPERTY(bool playing READ isPlaying WRITE setPlaying NOTIFY playingChanged)
  Q_PROPERTY(bool scrubbing READ isScrubbing NOTIFY scrubbingChanged)
  Q_PROPERTY(double duration READ duration NOTIFY durationChanged)
  Q_PROPERTY(int volume READ volume WRITE setVolume NOTIFY volumeChanged)
  Q_PROPERTY(bool muted READ isMuted WRITE setMuted NOTIFY volumeChanged)

 public:
  static Player* instance(const Context& context);
  ~Player() override;
  Q_DISABLE_COPY_MOVE(Player)

  // The pictures, or null if mpv cannot draw.
  PictureMaker* pictures() const { return pictures_.get(); }

  void setPictureSize(const QSize& pixels);
  // A picture from where someone drags to, until mpv has got there.
  void showStill(const QImage& still);

  // Opens a file, paused at its first picture, for whoever wants to show it. Another owner loses the player,
  // unless it is in use and this is only a preparation.
  void open(const QObject* owner, const QByteArray& path, bool hasPicture, bool isPreparation);
  void close(const QObject* owner);

  bool isOpenFor(const QObject* owner) const { return owner_ == owner; }

  bool isPlaying() const { return isPlaying_; }

  void setPlaying(bool playing);

  Q_INVOKABLE void toggle() { setPlaying(!isPlaying_); }

  // In seconds, right now; between two messages from mpv it is worked out.
  Q_INVOKABLE double position() const;

  double duration() const { return duration_; }

  void setDuration(double seconds);

  // Moving with the pointer: pauses, follows, and goes on afterwards.
  Q_INVOKABLE void startScrubbing();
  Q_INVOKABLE void scrubTo(double seconds);
  Q_INVOKABLE void stopScrubbing();
  // The same in steps, by wheel or key. Ends on its own.
  Q_INVOKABLE void scrubBy(double seconds);

  bool isScrubbing() const { return isScrubbing_; }

  // Whether mpv is still on its way to where it should be.
  bool isLate() const { return isScrubbing_ || seeks_.isBusy() || !isOpen_; }

  int volume() const { return volume_; }

  void setVolume(int percent);

  bool isMuted() const { return isMuted_; }

  void setMuted(bool muted);

  // Zoom as a factor of the size that fits, and the shift as a part of the picture's size.
  Q_INVOKABLE void setView(double zoom, double shiftX, double shiftY);
  Q_INVOKABLE void setBackground(const QColor& color);

 Q_SIGNALS:
  void playingChanged();
  void scrubbingChanged();
  void durationChanged();
  void volumeChanged();
  void moved();  // the position has jumped
  void pictureChanged();
  void opened();  // the first picture is there, or the sound can start
  void failed(const QString& reason);

 private:
  Player(JsonFile& memory, QObject* parent);

  bool startMpv();
  void release();
  void load();
  void makePictures();
  void drain();
  void take(const mpv_event& event);
  void takeProperty(const mpv_event_property& property);
  void seek(std::optional<double> to);
  void finishSeek();
  void arrive();
  void command(std::initializer_list<QByteArray> words);
  void set(const char* property, double value);
  void set(const char* property, bool value);
  void setAdvancing(bool advancing);

  JsonFile& memory_;
  std::shared_ptr<mpv_handle> handle_;
  std::unique_ptr<PictureMaker> pictures_;
  QSize pictureSize_;
  QColor background_;
  const QObject* owner_ = nullptr;
  QByteArray path_;
  bool hasPicture_ = false;
  bool isInUse_ = false;  // someone sees it, not only prepared
  bool canDraw_ = false;
  bool isLoadingAsked_ = false;
  qint64 expectedEntry_ = -1;  // mpv's number for our file; events of others are old
  qint64 currentEntry_ = -1;
  bool isOpen_ = false;

  bool isPlaying_ = false;
  bool isAtEnd_ = false;
  bool isAdvancing_ = false;
  double position_ = 0;
  QElapsedTimer sincePosition_;
  double duration_ = 0;
  int volume_ = 70;
  bool isMuted_ = false;

  Latest<double> seeks_;
  double sought_ = 0;
  bool isScrubbing_ = false;
  double target_ = 0;
  QTimer rest_;     // the pointer does not move any more
  QTimer letGo_;    // no more steps come
  QTimer giveUp_;   // mpv does not answer
  QTimer start_;    // decoding on the graphics card
  QTimer release_;  // nobody has watched anything for a while
};

}  // namespace peek
