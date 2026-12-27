#pragma once

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/media/MediaFacts.hpp"
#include "viewers/media/Player.hpp"
#include "viewers/media/StillReader.hpp"
#include "viewers/media/Waveform.hpp"

namespace peek {

// A video, or something to listen to.
class MediaDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(peek::Player* player READ player CONSTANT)
  Q_PROPERTY(QSize picture READ picture NOTIFY loaded)
  Q_PROPERTY(bool audible READ isAudible NOTIFY loaded)
  Q_PROPERTY(QString title READ title NOTIFY loaded)
  Q_PROPERTY(QString artist READ artist NOTIFY loaded)
  Q_PROPERTY(QString album READ album NOTIFY loaded)
  Q_PROPERTY(QImage cover READ cover NOTIFY loaded)
  Q_PROPERTY(bool covered READ isCovered NOTIFY loaded)
  Q_PROPERTY(QImage first READ first NOTIFY firstChanged)
  Q_PROPERTY(bool firstShown READ isFirstShown NOTIFY firstChanged)

 public:
  static const ViewerType kType;

  MediaDocument(const FileInfo& info, const Context& context);
  ~MediaDocument() override;
  Q_DISABLE_COPY_MOVE(MediaDocument)

  void load(JobPriority priority) override;
  void activate() override;
  void deactivate() override;

  qint64 memoryCost() const override { return facts_.cover.sizeInBytes() + first_.sizeInBytes(); }

  Player* player() const { return player_; }

  QSize picture() const { return facts_.picture; }

  bool isAudible() const { return !facts_.audioCodec.isEmpty(); }

  // The name of the file, if it has no title.
  QString title() const;

  QString artist() const { return facts_.artist; }

  QString album() const { return facts_.album; }

  bool isCovered() const { return !facts_.cover.isNull(); }

  QImage cover() const { return facts_.cover; }

  // The first picture, which is there before the player is ready.
  QImage first() const { return first_; }

  bool isFirstShown() const { return isFirstShown_; }

  const Waveform& waveform() const { return waveform_; }

  // Computes it, unless that has happened already.
  Q_INVOKABLE void wantWaveform();

 Q_SIGNALS:
  void loaded();
  void firstChanged();
  void waveformChanged();

 private:
  void take(MediaFacts facts);
  void describe();
  void follow();
  void readStill(double seconds);
  void showFirst();
  void hideFirst();

  Context context_;
  Player* player_;
  Job loading_;
  Job listening_;
  Job looking_;
  MediaFacts facts_;
  Waveform waveform_;
  std::shared_ptr<StillReader> stills_;  // used by one job at a time
  Latest<double> wantedStill_;
  QImage first_;
  bool isFirstShown_ = false;
  bool isLoaded_ = false;
  bool isListening_ = false;  // the waveform is there or on its way
  bool isActive_ = false;
};

}  // namespace peek
