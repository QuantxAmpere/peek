// The three functions that Thunar looks for in an extension.
#include "Extension.hpp"
#include "Thunarx.hpp"

// NOLINTBEGIN(readability-identifier-naming): Thunar chose the names
extern "C" {
G_MODULE_EXPORT void thunar_extension_initialize(ThunarxProviderPlugin* plugin);
G_MODULE_EXPORT void thunar_extension_shutdown();
G_MODULE_EXPORT void thunar_extension_list_types(const GType** types, gint* count);
}

void thunar_extension_initialize(ThunarxProviderPlugin* plugin) {
  thunarx_provider_plugin_set_resident(plugin,
                                       TRUE);  // its callbacks stay connected, so its code has to stay too
  const auto start = [](gpointer) -> gboolean {
    GApplication* application = g_application_get_default();
    if (application == nullptr || !GTK_IS_APPLICATION(application)) return G_SOURCE_REMOVE;
    // Never deleted: GTK may be gone already when static objects are.
    [[maybe_unused]] static const auto* const kExtension =
        new peek_thunar::Extension(GTK_APPLICATION(application));
    return G_SOURCE_REMOVE;
  };
  g_idle_add(start, nullptr);
}

void thunar_extension_shutdown() {}

void thunar_extension_list_types(const GType** types, gint* count) {
  *types = nullptr;
  *count = 0;
}

// NOLINTEND(readability-identifier-naming)
