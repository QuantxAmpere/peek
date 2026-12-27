#include "viewers/image/ImageEditor.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <algorithm>

#include "core/FileUri.hpp"
#include "shell/FileChooser.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

QByteArray folderOf(const QByteArray& path) {
  return path.first(std::max<qsizetype>(1, path.lastIndexOf('/')));
}

// "~/Pictures" for a folder in the home folder.
QString shortened(const QByteArray& folder) {
  const QString name = QFile::decodeName(folder);
  const QString home = QDir::homePath();
  if (name == home) return u"~"_s;
  return name.startsWith(home + u'/') ? u'~' + name.sliced(home.size()) : name;
}

}  // namespace

ImageEditor::ImageEditor(JobPool& jobs, FileInfo info)
    : jobs_(jobs), info_(std::move(info)), edit_(ImageEdits::all().of(info_.uri)) {}

ImageEditor::~ImageEditor() = default;

void ImageEditor::setPossible(bool isPossible, bool hasAlpha) {
  hasAlpha_ = hasAlpha;
  if (isPossible_ == isPossible) return;
  isPossible_ = isPossible;
  Q_EMIT possibleChanged();
  Q_EMIT changed();
}

void ImageEditor::refresh() {
  edit_ = ImageEdits::all().of(info_.uri);
  dismiss();
  Q_EMIT changed();
}

void ImageEditor::apply(const ImageEdit& edit) {
  // What is changed while it is being written would be lost.
  if (edit_ == edit || isBusy_) return;
  edit_ = edit;
  ImageEdits::all().keep(info_.uri, edit_);
  Q_EMIT changed();
}

void ImageEditor::setGray(bool isGray) {
  ImageEdit edit = edit_;
  edit.colors.isGray = isGray;
  apply(edit);
}

void ImageEditor::setBrightness(int value) {
  ImageEdit edit = edit_;
  edit.colors.brightness = std::clamp(value, -ColorAdjustments::kMost, ColorAdjustments::kMost);
  apply(edit);
}

void ImageEditor::setContrast(int value) {
  ImageEdit edit = edit_;
  edit.colors.contrast = std::clamp(value, -ColorAdjustments::kMost, ColorAdjustments::kMost);
  apply(edit);
}

void ImageEditor::setSaturation(int value) {
  ImageEdit edit = edit_;
  edit.colors.saturation = std::clamp(value, -ColorAdjustments::kMost, ColorAdjustments::kMost);
  apply(edit);
}

void ImageEditor::setHue(int value) {
  ImageEdit edit = edit_;
  edit.colors.hue = std::clamp(value, -ColorAdjustments::kMostHue, ColorAdjustments::kMostHue);
  apply(edit);
}

void ImageEditor::turn(int quarters) {
  ImageEdit edit = edit_;
  edit.quarters = (((edit.quarters + quarters) % 4) + 4) % 4;
  apply(edit);
}

void ImageEditor::reset() {
  apply({.quarters = edit_.quarters, .colors = {}});
}

void ImageEditor::save(bool overwrites) {
  if (!isUnsaved() || isBusy_) return;
  write({.from = info_.path,
         .to = info_.path,
         .edit = edit_,
         .known = overwrites ? std::nullopt : std::optional(info_.key())});
}

void ImageEditor::saveAs() {
  if (!isPossible_ || isBusy_) return;
  if (!chooser_) chooser_ = std::make_unique<FileChooser>();
  const QByteArray folder = folderOf(info_.path);
  const QString name = editedName(info_.name(), hasAlpha_);
  chooser_->save(u"Save image as"_s, folder, name,
                 [this, folder, name](FileChooser::Outcome outcome, const QByteArray& path) {
                   if (outcome == FileChooser::Outcome::kChosen)
                     write({.from = info_.path, .to = path, .edit = edit_, .known = {}});
                   if (outcome == FileChooser::Outcome::kMissing) ask(false, shortened(folder) + u'/' + name);
                 });
}

void ImageEditor::saveTo(const QString& path) {
  if (path.isEmpty() || isBusy_) return;
  QString whole = path;
  if (whole.startsWith("~/"_L1)) whole.replace(0, 1, QDir::homePath());
  if (!whole.startsWith(u'/')) whole.prepend(QFile::decodeName(folderOf(info_.path)) + u'/');
  pathWanted_ = path;  // if it does not work, the text is still there
  write({.from = info_.path, .to = QFile::encodeName(whole), .edit = edit_, .known = {}, .isNew = true});
}

void ImageEditor::dismiss() {
  ask(false, {});
}

void ImageEditor::ask(bool toOverwrite, const QString& path) {
  asksToOverwrite_ = toOverwrite;
  pathWanted_ = path;
  Q_EMIT askingChanged();
}

void ImageEditor::write(const SaveRequest& request) {
  isBusy_ = true;
  Q_EMIT busyChanged();
  saving_ = jobs_.run(
      JobPriority::kInteractive, this,
      [request](const std::stop_token& stop) { return saveImage(request, stop); },
      [this, request](const Result<SaveResult>& result) {
        isBusy_ = false;
        Q_EMIT busyChanged();
        take(request, result);
      });
}

void ImageEditor::take(const SaveRequest& request, const Result<SaveResult>& result) {
  if (!result) {
    const QString& detail = result.error().detail;
    Q_EMIT failed(u"Not saved. "_s + (detail.isEmpty() ? errorSentence(result.error().kind) : detail));
    return;
  }
  if (*result == SaveResult::kIsReadOnly) {
    saveAs();
    return;
  }
  if (*result == SaveResult::kHasChanged) {
    ask(true, {});
    return;
  }
  dismiss();
  QString text = u"Saved"_s;
  if (request.to != request.from) {
    const QString name = QFile::decodeName(request.to.sliced(request.to.lastIndexOf('/') + 1));
    text += u" as %1 in %2"_s.arg(name, shortened(folderOf(request.to)));
  }
  if (*result == SaveResult::kSavedWithoutFacts)
    text += u", but without what the camera has written into it: this format has no place for that"_s;
  // This document stays as it is until the one of the new file takes its place.
  ImageEdits::all().keep(info_.uri, {});
  Q_EMIT saved(uriFromPath(request.to), text);
}

}  // namespace peek
