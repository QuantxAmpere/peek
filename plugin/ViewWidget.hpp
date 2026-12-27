#pragma once

#include <gtk/gtk.h>
#include <string>
#include <vector>

// What the plugin does with a ThunarStandardView, the widget that shows a folder. Thunar has no API for this;
// the names of types and properties are all there is.
namespace peek_thunar::view_widget {

bool isView(gpointer widget);
// The view that a widget is in, or null.
GtkWidget* findAround(GtkWidget* widget);

std::vector<std::string> selectedUris(GtkWidget* view, std::size_t limit);
// Selects the neighbor of the current file.
void move(GtkWidget* view, int dx, int dy);
// Goes into a selected folder.
void enter(GtkWidget* view, const std::string& uri);

}  // namespace peek_thunar::view_widget
