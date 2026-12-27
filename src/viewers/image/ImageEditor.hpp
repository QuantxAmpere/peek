#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QMatrix4x4>
#include <QObject>
#include <memory>

#include "core/FileInfo.hpp"
#include "core/JobPool.hpp"
#include "viewers/image/ImageEdits.hpp"
#include "viewers/image/ImageSaver.hpp"

namespace peek {

class FileChooser;

// Turns an image, changes its colors, and saves it. The file only changes when saving.
class ImageEditor : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Images have one")
  // Whether the result could be saved: not for drawings and animations.
  Q_PROPERTY(bool possible READ isPossible NOTIFY possibleChanged)
  Q_PROPERTY(int quarters READ quarters NOTIFY changed)
  Q_PROPERTY(bool gray READ isGray WRITE setGray NOTIFY changed)
  Q_PROPERTY(int brightness READ brightness WRITE setBrightness NOTIFY changed)
  Q_PROPERTY(int contrast READ contrast WRITE setContrast NOTIFY changed)
  Q_PROPERTY(int saturation READ saturation WRITE setSaturation NOTIFY changed)
  Q_PROPERTY(int hue READ hue WRITE setHue NOTIFY changed)
  Q_PROPERTY(QMatrix4x4 matrix READ matrix NOTIFY changed)
  Q_PROPERTY(bool unsaved READ isUnsaved NOTIFY changed)
  Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)
  // Another program has written to the file since it was opened: overwrite it?
  Q_PROPERTY(bool asksToOverwrite READ asksToOverwrite NOTIFY askingChanged)
  // Where to save it, if the desktop has no dialog that asks for that. Else empty.
  Q_PROPERTY(QString pathWanted READ pathWanted NOTIFY askingChanged)

 public:
  ImageEditor(JobPool& jobs, FileInfo info);
  ~ImageEditor() override;
  Q_DISABLE_COPY_MOVE(ImageEditor)

  void setPossible(bool isPossible, bool hasAlpha);
  // Once the image is not seen any more: after saving it with another name, nothing is changed in this one.
  void refresh();

  bool isPossible() const { return isPossible_; }

  int quarters() const { return edit_.quarters; }

  bool isGray() const { return edit_.colors.isGray; }

  int brightness() const { return edit_.colors.brightness; }

  int contrast() const { return edit_.colors.contrast; }

  int saturation() const { return edit_.colors.saturation; }

  int hue() const { return edit_.colors.hue; }

  void setGray(bool isGray);
  void setBrightness(int value);
  void setContrast(int value);
  void setSaturation(int value);
  void setHue(int value);

  QMatrix4x4 matrix() const { return edit_.colors.matrix(); }

  bool isUnsaved() const { return isPossible_ && !edit_.isNothing(); }

  bool isBusy() const { return isBusy_; }

  bool asksToOverwrite() const { return asksToOverwrite_; }

  QString pathWanted() const { return pathWanted_; }

  Q_INVOKABLE void turn(int quarters);  // positive is clockwise
  Q_INVOKABLE void reset();             // the colors
  Q_INVOKABLE void save(bool overwrites = false);
  Q_INVOKABLE void saveAs();
  Q_INVOKABLE void saveTo(const QString& path);  // an answer to `pathWanted`
  Q_INVOKABLE void dismiss();                    // whatever is asked

 Q_SIGNALS:
  void possibleChanged();
  void changed();
  void busyChanged();
  void askingChanged();
  void saved(const QByteArray& uri, const QString& text);
  void failed(const QString& text);

 private:
  void apply(const ImageEdit& edit);
  void write(const SaveRequest& request);
  void take(const SaveRequest& request, const Result<SaveResult>& result);
  void ask(bool toOverwrite, const QString& path);

  JobPool& jobs_;
  FileInfo info_;
  std::unique_ptr<FileChooser> chooser_;
  Job saving_;
  ImageEdit edit_;
  bool isPossible_ = false;
  bool hasAlpha_ = false;
  bool isBusy_ = false;
  bool asksToOverwrite_ = false;
  QString pathWanted_;
};

}  // namespace peek
