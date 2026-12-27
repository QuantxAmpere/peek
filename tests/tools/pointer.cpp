// A mouse for tools/headless, where there is none. Reads what to do from its input, a command per line:
//
//   move <x> <y>      to a place on the screen
//   drag <x> <y> [ms]  the same, evenly over this time, 200 if there is none
//   down, up, click   the left button
//   wheel <steps>     positive goes down
//   sleep <ms>
//
// The size of the screen is its only argument: pointer 2560x1600
#include <linux/input-event-codes.h>
#include <virtual-pointer.h>
#include <wayland-client.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>

namespace {

struct Globals {
  zwlr_virtual_pointer_manager_v1* manager = nullptr;
};

void onGlobal(void* data, wl_registry* registry, std::uint32_t name, const char* interface,
              std::uint32_t /*version*/) {
  if (std::strcmp(interface, zwlr_virtual_pointer_manager_v1_interface.name) != 0) return;
  static_cast<Globals*>(data)->manager = static_cast<zwlr_virtual_pointer_manager_v1*>(
      wl_registry_bind(registry, name, &zwlr_virtual_pointer_manager_v1_interface, 1));
}

void onGlobalRemove(void* /*data*/, wl_registry* /*registry*/, std::uint32_t /*name*/) {}

std::uint32_t now() {
  using std::chrono::steady_clock;
  return static_cast<std::uint32_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(steady_clock::now().time_since_epoch()).count());
}

class Pointer {
 public:
  Pointer(wl_display* display, zwlr_virtual_pointer_v1* pointer, unsigned width, unsigned height)
      : display_(display), pointer_(pointer), width_(width), height_(height) {}

  void move(double x, double y) {
    x_ = x;
    y_ = y;
    zwlr_virtual_pointer_v1_motion_absolute(pointer_, now(), static_cast<std::uint32_t>(x),
                                            static_cast<std::uint32_t>(y), width_, height_);
    send();
  }

  void drag(double x, double y, int milliseconds) {
    constexpr int kStep = 5;
    const int steps = std::max(1, milliseconds / kStep);
    const double fromX = x_;
    const double fromY = y_;
    for (int i = 1; i <= steps; ++i) {
      move(fromX + ((x - fromX) * i / steps), fromY + ((y - fromY) * i / steps));
      wait(kStep);
    }
  }

  void press(bool isDown) {
    zwlr_virtual_pointer_v1_button(
        pointer_, now(), BTN_LEFT,
        isDown ? WL_POINTER_BUTTON_STATE_PRESSED : WL_POINTER_BUTTON_STATE_RELEASED);
    send();
  }

  void wheel(int steps) {
    constexpr double kStep = 15;
    zwlr_virtual_pointer_v1_axis_source(pointer_, WL_POINTER_AXIS_SOURCE_WHEEL);
    zwlr_virtual_pointer_v1_axis_discrete(pointer_, now(), WL_POINTER_AXIS_VERTICAL_SCROLL,
                                          wl_fixed_from_double(kStep * steps), steps);
    send();
  }

  static void wait(int milliseconds) { std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds)); }

 private:
  void send() {
    zwlr_virtual_pointer_v1_frame(pointer_);
    wl_display_roundtrip(display_);
  }

  wl_display* display_;
  zwlr_virtual_pointer_v1* pointer_;
  unsigned width_;
  unsigned height_;
  double x_ = 0;
  double y_ = 0;
};

}  // namespace

int main(int argc, char** argv) {
  unsigned width = 0;
  unsigned height = 0;
  char cross = 0;
  std::istringstream size(argc > 1 ? argv[1] : "");
  if (!(size >> width >> cross >> height)) {
    std::cerr << "usage: pointer <width>x<height>\n";
    return 2;
  }
  wl_display* display = wl_display_connect(nullptr);
  if (display == nullptr) {
    std::cerr << "pointer: no compositor\n";
    return 1;
  }
  Globals globals;
  static constexpr wl_registry_listener kListener = {.global = onGlobal, .global_remove = onGlobalRemove};
  wl_registry* registry = wl_display_get_registry(display);
  wl_registry_add_listener(registry, &kListener, &globals);
  wl_display_roundtrip(display);
  if (globals.manager == nullptr) {
    std::cerr << "pointer: the compositor has no virtual pointers\n";
    return 1;
  }
  zwlr_virtual_pointer_v1* device =
      zwlr_virtual_pointer_manager_v1_create_virtual_pointer(globals.manager, nullptr);
  Pointer pointer(display, device, width, height);
  pointer.move(1, 1);
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream words(line);
    std::string command;
    double x = 0;
    double y = 0;
    int milliseconds = 200;
    words >> command >> x >> y;
    if (!words) words.clear();
    if (int number = 0; words >> number) milliseconds = number;
    if (command == "move") pointer.move(x, y);
    if (command == "drag") pointer.drag(x, y, milliseconds);
    if (command == "down" || command == "up") pointer.press(command == "down");
    if (command == "click") {
      pointer.press(true);
      Pointer::wait(30);
      pointer.press(false);
    }
    if (command == "wheel") pointer.wheel(static_cast<int>(x));
    if (command == "sleep") Pointer::wait(static_cast<int>(x));
  }
  zwlr_virtual_pointer_v1_destroy(device);
  zwlr_virtual_pointer_manager_v1_destroy(globals.manager);
  wl_registry_destroy(registry);
  wl_display_disconnect(display);
  return 0;
}
