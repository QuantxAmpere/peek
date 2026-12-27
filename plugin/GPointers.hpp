#pragma once

#include <gtk/gtk.h>
#include <memory>

namespace peek_thunar {

struct Unref {
  void operator()(void* object) const { g_object_unref(object); }
};

struct Free {
  void operator()(void* memory) const { g_free(memory); }
};

struct FreeError {
  void operator()(GError* error) const { g_error_free(error); }
};

struct FreePath {
  void operator()(GtkTreePath* path) const { gtk_tree_path_free(path); }
};

template <typename T>
using ObjectPointer = std::unique_ptr<T, Unref>;
using CharPointer = std::unique_ptr<char, Free>;
using ErrorPointer = std::unique_ptr<GError, FreeError>;
using PathPointer = std::unique_ptr<GtkTreePath, FreePath>;

}  // namespace peek_thunar
