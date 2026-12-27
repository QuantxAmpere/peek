#pragma once

#include <QByteArray>
#include <QByteArrayList>
#include <QPoint>
#include <Qt>
#include <chrono>
#include <vector>

namespace peek {

// Something that a user does several times in a row.
struct BenchStep {
  int times = 0;
  std::chrono::milliseconds every{0};
  QPoint wheel;  // as in QWheelEvent::angleDelta()
  Qt::KeyboardModifiers modifiers;
  // Lets everything come to rest afterwards, and measures how long it takes until the picture is sharp.
  bool rests = true;
  QPoint drag = {};  // instead of the wheel: how far the mouse moves with its button held
  QPoint from = {};  // where it is pressed, from the right if negative; the middle if null
  char key = 0;      // instead of both
};

QByteArrayList benchNames();
std::vector<BenchStep> benchScript(const QByteArray& name);

}  // namespace peek
