#pragma once

// Thunar's headers do not say that their functions are C. What they include does, and must not be inside of
// the block.
#include <gtk/gtk.h>

extern "C" {
#include <thunarx/thunarx.h>
}
