#pragma once

#include <QStringList>
#include <QVariantList>
#include <memory>

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/gcode/GcodeColors.hpp"
#include "viewers/gcode/GcodeFile.hpp"
#include "viewers/gcode/GcodeModel.hpp"

namespace peek {

// The moves of a printer. The lines are there layer by layer while the file is being read.
class GcodeDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(QVariantList details READ details NOTIFY loaded)        // {label, value}
  Q_PROPERTY(QVariantList types READ types NOTIFY loaded)            // {type, name, time, share, color}, the longest first
  Q_PROPERTY(QVariantList colorModes READ colorModes NOTIFY loaded)  // {value, label}: those that make a difference
  Q_PROPERTY(int colorMode READ colorMode WRITE setColorMode NOTIFY colorModeChanged)
  Q_PROPERTY(QVariantMap legend READ legend NOTIFY lookChanged)  // {low, high}, empty without a gradient
  Q_PROPERTY(QVariantList plates READ plates NOTIFY loaded)      // {value, label}
  Q_PROPERTY(QString plate READ plate WRITE setPlate NOTIFY loaded)
  Q_PROPERTY(int layers READ layers NOTIFY grown)
  Q_PROPERTY(bool complete READ isComplete NOTIFY grown)

 public:
  static const ViewerType kType;

  GcodeDocument(const FileInfo& info, const Context& context);

  void load(JobPriority priority) override;
  void activate() override;
  qint64 memoryCost() const override;

  QVariantList details() const { return details_; }

  QVariantList types() const;
  QVariantList colorModes() const;

  int colorMode() const { return static_cast<int>(mode_); }

  void setColorMode(int mode);
  QVariantMap legend() const;
  QVariantList plates() const;

  QString plate() const { return plate_; }

  void setPlate(const QString& plate);

  int layers() const { return model_ ? static_cast<int>(model_->layers.size()) : 0; }

  bool isComplete() const { return model_ && model_->isDone; }

  Q_INVOKABLE QString heightAt(int layer) const;     // of a layer above the bed: "12.40 mm"
  Q_INVOKABLE QString timeAt(double seconds) const;  // "1:23:45", in the time of the slicer

  // Null until the first lines are there. Another one replaces it when there are more.
  const std::shared_ptr<const GcodeModel>& model() const { return model_; }

  const GcodeComments& comments() const { return comments_; }

  // Where the print is or is going to be.
  const Bounds& bounds() const;

  // How much of the file has been read, 0 to 1.
  double progress() const { return progress_; }

  // Seconds of the slicer's estimate for one of ours.
  double timeScale() const;

  const std::shared_ptr<const GcodeLook>& look() const { return look_; }

  GcodeColorMode modeBefore() const { return modeBefore_; }

  GcodeColorMode mode() const { return mode_; }

 Q_SIGNALS:
  void loaded();
  void grown();
  void lookChanged();
  void colorModeChanged();

 private:
  struct Update;

  void read(JobPriority priority);
  void take(Update update);
  void makeDetails();

  JobPool& jobs_;
  Job reading_;
  Job coloring_;
  std::shared_ptr<const GcodeModel> model_;
  GcodeComments comments_;
  Bounds guess_;
  double progress_ = 0;
  QStringList plates_;
  QString plate_;
  QVariantList details_;
  std::shared_ptr<const GcodeLook> look_;
  GcodeColorMode modeBefore_ = GcodeColorMode::kType;
  GcodeColorMode mode_ = GcodeColorMode::kType;
};

}  // namespace peek
