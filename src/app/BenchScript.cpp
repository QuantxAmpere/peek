#include "app/BenchScript.hpp"

#include <map>

namespace peek {
namespace {

using std::chrono_literals::operator""ms;

constexpr QPoint kIn(0, 120);
constexpr QPoint kOut(0, -120);
constexpr QPoint kUp(0, 120);
constexpr QPoint kDown(0, -120);

const std::map<QByteArray, std::vector<BenchStep>>& scripts() {
  // A step of the wheel is 90 pixels, so one every 15 ms is 6000 pixels per second.
  static const std::map<QByteArray, std::vector<BenchStep>> kAll = {
      {"image-zoom",
       {{.times = 45, .every = 30ms, .wheel = kIn, .modifiers = {}, .rests = false},
        {.times = 45, .every = 30ms, .wheel = kOut, .modifiers = {}, .rests = false},
        {.times = 45, .every = 30ms, .wheel = kIn, .modifiers = {}},
        {.times = 45, .every = 30ms, .wheel = kOut, .modifiers = {}}}},
      {"pdf-scroll",
       {{.times = 20, .every = 50ms, .wheel = kDown, .modifiers = {}},
        {.times = 3, .every = 100ms, .wheel = kDown, .modifiers = {}},
        {.times = 130, .every = 15ms, .wheel = kDown, .modifiers = {}},
        {.times = 100, .every = 15ms, .wheel = kUp, .modifiers = {}},
        {.times = 8, .every = 40ms, .wheel = kIn, .modifiers = Qt::ControlModifier},
        {.times = 20, .every = 50ms, .wheel = kDown, .modifiers = {}},
        {.times = 16, .every = 40ms, .wheel = kOut, .modifiers = Qt::ControlModifier},
        {.times = 60, .every = 15ms, .wheel = kDown, .modifiers = {}}}},
      // Around it twice, then closer and around it again.
      {"model-turn",
       {{.times = 400, .every = 4ms, .wheel = {}, .modifiers = {}, .rests = true, .drag = {5, 1}},
        {.times = 200, .every = 4ms, .wheel = {}, .modifiers = {}, .rests = true, .drag = {-8, -1}},
        {.times = 10, .every = 40ms, .wheel = kIn, .modifiers = {}},
        {.times = 400, .every = 4ms, .wheel = {}, .modifiers = {}, .rests = true, .drag = {5, 0}}}},
      // The upper handle of the layers of G-code, all the way down and up again.
      {"layer-drag",
       {{.times = 230,
         .every = 4ms,
         .wheel = {},
         .modifiers = {},
         .rests = false,
         .drag = {0, 4},
         .from = {-34, 80}},
        {.times = 1,
         .every = 4ms,
         .wheel = {},
         .modifiers = {},
         .rests = true,
         .drag = {0, -200},
         .from = {-34, 1000}},
        {.times = 200,
         .every = 4ms,
         .wheel = {},
         .modifiers = {},
         .rests = true,
         .drag = {0, -4},
         .from = {-34, 800}}}},
      // The last third of a print, while the camera turns.
      {"print",
       {{.times = 1,
         .every = 4ms,
         .wheel = {},
         .modifiers = {},
         .rests = true,
         .drag = {0, 1},
         .from = {-34, 400}},
        {.times = 1, .every = 4ms, .wheel = {}, .modifiers = {}, .rests = false, .key = 's'},
        {.times = 500, .every = 4ms, .wheel = {}, .modifiers = {}, .rests = false},
        {.times = 1000, .every = 4ms, .wheel = {}, .modifiers = {}, .rests = false, .drag = {1, 0}}}},
      // Every step of the wheel is two seconds.
      {"video-scrub",
       {{.times = 25, .every = 40ms, .wheel = kDown, .modifiers = {}},
        {.times = 100, .every = 15ms, .wheel = kUp, .modifiers = {}},
        {.times = 100, .every = 15ms, .wheel = kDown, .modifiers = {}}}},
      {"text-scroll",
       {{.times = 20, .every = 50ms, .wheel = kDown, .modifiers = {}},
        {.times = 3, .every = 100ms, .wheel = kDown, .modifiers = {}},
        {.times = 150, .every = 15ms, .wheel = kDown, .modifiers = {}},
        {.times = 100, .every = 15ms, .wheel = kUp, .modifiers = {}},
        {.times = 100, .every = 8ms, .wheel = kDown, .modifiers = {}}}},
  };
  return kAll;
}

}  // namespace

QByteArrayList benchNames() {
  QByteArrayList names;
  for (const auto& [name, script] : scripts())
    names.append(name);
  return names;
}

std::vector<BenchStep> benchScript(const QByteArray& name) {
  const auto script = scripts().find(name);
  return script == scripts().end() ? std::vector<BenchStep>() : script->second;
}

}  // namespace peek
