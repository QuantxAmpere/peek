// Only used by the development build: the address sanitizer asks for its defaults here.
//
// protect_shadow_gap: NVIDIA's driver maps memory where the sanitizer would not allow it, and OpenGL would
// not start. detect_leaks: the driver, GTK and fontconfig keep memory until the end of the process.
extern "C" const char* __asan_default_options();  // NOLINT(bugprone-reserved-identifier,readability-identifier-naming): not our name

extern "C" const char* __asan_default_options() {  // NOLINT(bugprone-reserved-identifier,readability-identifier-naming):
                                                   // not our name
  return "protect_shadow_gap=0:detect_leaks=0";
}
