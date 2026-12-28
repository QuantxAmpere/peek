#pragma once

#include <gtk/gtk.h>
#include <optional>
#include <string>
#include <vector>

// What the plugin does with a ThunarStandardView, the widget that shows a folder. Thunar has no API for this;
// the names of types and properties are all there is.
namespace peek_thunar::view_widget {

bool isView(gpointer widget);
// The view that a widget is in, or null.
GtkWidget* findAround(GtkWidget* widget);

std::vector<std::string> selectedUris(GtkWidget* view, std::size_t limit);

struct Place {
  int index = 0;
  int count = 0;
};

// Where the current file is among all that the view shows.
std::optional<Place> placeOfCurrent(GtkWidget* view);
// Selects the neighbor of the current file. With `wrap`, the first one comes after the last one.
void move(GtkWidget* view, int dx, int dy, bool wrap);
// Goes into a selected folder.
void enter(GtkWidget* view, const std::string& uri);

}  // namespace peek_thunar::view_widget
