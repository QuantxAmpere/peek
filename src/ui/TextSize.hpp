#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QObject>
#include <cstdint>

#include "core/JsonFile.hpp"
#include "core/Settings.hpp"

namespace peek {

// How large one kind of text is. The settings say how large it is at first. Zooming changes it for every file
// of that kind: until the next one comes, or for good, which the settings decide as well.
class TextSize : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("TextSizes has them")
  Q_PROPERTY(double pixels READ pixels NOTIFY changed)
  Q_PROPERTY(double zoom READ zoom NOTIFY changed)

 public:
  enum class Kind : std::uint8_t { kText, kBinary };

  // `memory` keeps the size that someone zoomed to.
  TextSize(Kind kind, Settings& settings, JsonFile& memory);

  double pixels() const { return zoomed_ > 0 ? zoomed_ : usual_; }

  double zoom() const { return pixels() / usual_; }  // 1 is what the settings say

  Q_INVOKABLE void zoomBy(double steps);  // one step is one key press
  Q_INVOKABLE void reset();
  void nextFile();

 Q_SIGNALS:
  void changed();

 private:
  int usual() const;
  void settingsChanged();
  void setZoomed(double pixels);

  Kind kind_;
  Settings& settings_;
  JsonFile& memory_;
  double usual_;
  double zoomed_ = 0;  // pixels; 0 while nobody has zoomed
};

}  // namespace peek
