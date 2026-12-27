#pragma once

#include <QTimer>
#include <QVariantAnimation>
#include <optional>

#include "scene/SceneItem.hpp"
#include "viewers/gcode/GcodeDocument.hpp"
#include "viewers/gcode/GcodePlayer.hpp"

namespace peek {

// Shows a print at the moment that its player says.
class GcodeItem : public SceneItem {
  Q_OBJECT
  QML_ELEMENT
  Q_PROPERTY(peek::GcodePlayer* player READ player WRITE setPlayer NOTIFY playerChanged)
  Q_PROPERTY(int hiddenTypes MEMBER hiddenTypes_ WRITE setHiddenTypes NOTIFY lookChanged)  // a bit for each
  Q_PROPERTY(double travels READ travels WRITE setTravels NOTIFY lookChanged)              // how visible they are
  Q_PROPERTY(double dimming READ dimming WRITE setDimming NOTIFY lookChanged)              // of the layers below the upper one
  Q_PROPERTY(double bedDrawn READ bedDrawn WRITE setBedDrawn NOTIFY lookChanged)
  Q_PROPERTY(double nozzle READ nozzle WRITE setNozzle NOTIFY lookChanged)  // how visible it is
  Q_PROPERTY(int colorDuration MEMBER colorDuration_ NOTIFY lookChanged)    // of a change of all colors, in ms
  Q_PROPERTY(QColor hot READ hot WRITE setHot NOTIFY lookChanged)

 public:
  // Everything that the renderer needs.
  struct State {
    SceneState scene;
    std::shared_ptr<const GcodeModel> model;
    std::shared_ptr<const GcodeLook> look;
    GcodePalette before{};
    GcodePalette now{};
    float colorChange = 1;
    float time = 0;
    float secondsPerSecond = 0;  // real ones per second of the print
    float cooled = 0;
    float heat = 0;
    float lowestStart = 0;
    float upperStart = 0;
    float dimming = 0;
    int hiddenTypes = 0;
    float travels = 0;
    QVector3D nozzleAt;
    float nozzle = 0;
    QColor hot;
    float pixel = 0;  // its size at a distance of 1
    bool isMoving = false;
  };

  explicit GcodeItem(QQuickItem* parent = nullptr);

  GcodePlayer* player() const { return player_; }

  void setPlayer(GcodePlayer* player);

  void setHiddenTypes(int types) { set(hiddenTypes_, types); }

  double travels() const { return travels_; }

  void setTravels(double strength) { set(travels_, strength); }

  double dimming() const { return dimming_; }

  void setDimming(double amount) { set(dimming_, amount); }

  double bedDrawn() const { return bedDrawn_; }

  void setBedDrawn(double part) { set(bedDrawn_, part); }

  double nozzle() const { return nozzle_; }

  void setNozzle(double strength) { set(nozzle_, strength); }

  QColor hot() const { return hot_; }

  void setHot(const QColor& color) { set(hot_, color); }

  SceneState scene() const override;
  State state() const;

  // The renderer has all colors now, so they can change.
  Q_INVOKABLE void beginColorChange();

 Q_SIGNALS:
  void playerChanged();
  void lookChanged();

 protected:
  QQuickRhiItemRenderer* createRenderer() override;

 private:
  template <typename Value>
  void set(Value& value, const Value& to) {
    if (value == to) return;
    value = to;
    Q_EMIT lookChanged();
    update();
  }

  GcodeDocument* gcode() const { return player_ ? player_->gcode() : nullptr; }

  void follow();
  void adjustCamera();
  void moved();

  QPointer<GcodePlayer> player_;
  QPointer<GcodeDocument> followed_;
  QPointer<OrbitCamera> watched_;
  int hiddenTypes_ = 0;
  double travels_ = 0;
  double dimming_ = 0;
  double bedDrawn_ = 1;
  double nozzle_ = 0;
  int colorDuration_ = 0;
  QColor hot_;
  QTimer rest_;  // runs while the picture changes in every frame
  QVariantAnimation colorChange_;
};

}  // namespace peek
