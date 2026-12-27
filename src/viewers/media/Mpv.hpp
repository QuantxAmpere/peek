#pragma once

#include <memory>

struct mpv_handle;

namespace peek {

// CUDA and Vulkan never finish starting next to the address sanitizer, so the development build decodes on
// the processor.
#if __has_feature(address_sanitizer)
constexpr bool kDecodesOnCard = false;
#else
constexpr bool kDecodesOnCard = true;
#endif

// An mpv that is set up for showing single files inside of our window. Null if it does not start.
std::shared_ptr<mpv_handle> createMpv();

}  // namespace peek
