#include "ViewWidget.hpp"

#include <exo/exo.h>
#include <memory>
#include <optional>

#include "GPointers.hpp"
#include "Grid.hpp"
#include "Thunarx.hpp"

namespace peek_thunar::view_widget {
namespace {

struct FreeFiles {
  void operator()(GList* files) const { thunarx_file_info_list_free(files); }
};

struct FreePaths {
  void operator()(GList* paths) const {
    g_list_free_full(paths, [](gpointer path) { gtk_tree_path_free(static_cast<GtkTreePath*>(path)); });
  }
};

using FileList = std::unique_ptr<GList, FreeFiles>;
using PathList = std::unique_ptr<GList, FreePaths>;

FileList selectedFiles(GtkWidget* view) {
  GList* files = nullptr;
  g_object_get(view, "selected-files", &files, nullptr);
  return FileList(files);
}

// The file in a row. It is in the first column that holds files.
ObjectPointer<GObject> fileAt(GtkTreeModel* model, GtkTreePath* path) {
  GtkTreeIter row;
  if (gtk_tree_model_get_iter(model, &row, path) == FALSE) return nullptr;
  for (int column = 0; column < gtk_tree_model_get_n_columns(model); ++column) {
    const GType type = gtk_tree_model_get_column_type(model, column);
    if (g_type_is_a(type, G_TYPE_OBJECT) == FALSE) continue;
    GObject* object = nullptr;
    gtk_tree_model_get(model, &row, column, &object, -1);
    ObjectPointer<GObject> owner(object);
    if (object != nullptr && THUNARX_IS_FILE_INFO(object)) return owner;
  }
  return nullptr;
}

PathPointer currentInIcons(ExoIconView* icons) {
  GtkTreePath* cursor = nullptr;
  exo_icon_view_get_cursor(icons, &cursor, nullptr);
  PathPointer current(cursor);
  if (current == nullptr || exo_icon_view_path_is_selected(icons, current.get()) == FALSE) {
    const PathList selected(exo_icon_view_get_selected_items(icons));
    if (selected == nullptr) return nullptr;
    current.reset(gtk_tree_path_copy(static_cast<GtkTreePath*>(g_list_last(selected.get())->data)));
  }
  return current;
}

PathPointer neighborInIcons(ExoIconView* icons, GtkTreeModel* model, int dx, int dy, bool wrap) {
  const PathPointer current = currentInIcons(icons);
  if (current == nullptr) return nullptr;
  ExoIconViewLayoutMode layout = EXO_ICON_VIEW_LAYOUT_ROWS;
  g_object_get(icons, "layout-mode", &layout, nullptr);
  const Grid grid{.count = gtk_tree_model_iter_n_children(model, nullptr), .fillsRows = layout == EXO_ICON_VIEW_LAYOUT_ROWS, .cellAt = [icons](int index) {
                    const PathPointer path(gtk_tree_path_new_from_indices(index, -1));
                    return Cell{.row = exo_icon_view_get_item_row(icons, path.get()), .column = exo_icon_view_get_item_column(icons, path.get())};
                  }};
  const auto next = neighbor(grid, gtk_tree_path_get_indices(current.get())[0], dx, dy, wrap);
  return PathPointer(next ? gtk_tree_path_new_from_indices(*next, -1) : nullptr);
}

// The last visible row in or below a row.
PathPointer deepestOpen(GtkTreeView* tree, GtkTreeModel* model, PathPointer path) {
  while (gtk_tree_view_row_expanded(tree, path.get()) != FALSE) {
    GtkTreeIter row;
    if (gtk_tree_model_get_iter(model, &row, path.get()) == FALSE) break;
    const int children = gtk_tree_model_iter_n_children(model, &row);
    if (children == 0) break;
    gtk_tree_path_append_index(path.get(), children - 1);
  }
  return path;
}

PathPointer nextRow(GtkTreeView* tree, GtkTreeModel* model, PathPointer path) {
  GtkTreeIter row;
  if (gtk_tree_view_row_expanded(tree, path.get()) != FALSE) {
    gtk_tree_path_down(path.get());
    if (gtk_tree_model_get_iter(model, &row, path.get()) != FALSE) return path;
    gtk_tree_path_up(path.get());
  }
  while (gtk_tree_path_get_depth(path.get()) > 0) {
    gtk_tree_path_next(path.get());
    if (gtk_tree_model_get_iter(model, &row, path.get()) != FALSE) return path;
    gtk_tree_path_up(path.get());
  }
  return nullptr;
}

PathPointer previousRow(GtkTreeView* tree, GtkTreeModel* model, PathPointer path) {
  if (gtk_tree_path_prev(path.get()) != FALSE) return deepestOpen(tree, model, std::move(path));
  if (gtk_tree_path_get_depth(path.get()) <= 1) return nullptr;
  gtk_tree_path_up(path.get());
  return path;
}

PathPointer currentInTree(GtkTreeView* tree) {
  GtkTreeSelection* selection = gtk_tree_view_get_selection(tree);
  GtkTreePath* cursor = nullptr;
  gtk_tree_view_get_cursor(tree, &cursor, nullptr);
  PathPointer current(cursor);
  if (current == nullptr || gtk_tree_selection_path_is_selected(selection, current.get()) == FALSE) {
    const PathList selected(gtk_tree_selection_get_selected_rows(selection, nullptr));
    if (selected == nullptr) return nullptr;
    current.reset(gtk_tree_path_copy(static_cast<GtkTreePath*>(selected->data)));
  }
  return current;
}

PathPointer neighborInTree(GtkTreeView* tree, GtkTreeModel* model, int direction, bool wrap) {
  PathPointer current = currentInTree(tree);
  if (current == nullptr) return nullptr;
  PathPointer next = direction > 0 ? nextRow(tree, model, std::move(current)) : previousRow(tree, model, std::move(current));
  if (next != nullptr || !wrap) return next;
  if (direction > 0) return PathPointer(gtk_tree_path_new_first());
  return deepestOpen(tree, model, PathPointer(gtk_tree_path_new_from_indices(gtk_tree_model_iter_n_children(model, nullptr) - 1, -1)));
}

// Rows of open folders count like all others.
Place placeInTree(GtkTreeView* tree, GtkTreeModel* model, GtkTreePath* current) {
  struct Search {
    GtkTreeModel* model = nullptr;
    GtkTreePath* current = nullptr;
    Place place;
  };

  Search search{.model = model, .current = current, .place = {.index = gtk_tree_path_get_indices(current)[0], .count = gtk_tree_model_iter_n_children(model, nullptr)}};
  const auto add = [](GtkTreeView*, GtkTreePath* open, gpointer data) {
    auto& [rows, wanted, place] = *static_cast<Search*>(data);
    GtkTreeIter row;
    if (gtk_tree_model_get_iter(rows, &row, open) == FALSE) return;
    const int children = gtk_tree_model_iter_n_children(rows, &row);
    place.count += children;
    if (gtk_tree_path_is_ancestor(open, wanted) != FALSE) {
      place.index += 1 + gtk_tree_path_get_indices(wanted)[gtk_tree_path_get_depth(open)];
    } else if (gtk_tree_path_compare(open, wanted) < 0) {
      place.index += children;
    }
  };
  gtk_tree_view_map_expanded_rows(tree, add, &search);
  return search.place;
}

ObjectPointer<GtkTreeModel> modelOf(GtkWidget* child) {
  GtkTreeModel* model = nullptr;
  if (child != nullptr) g_object_get(child, "model", &model, nullptr);
  return ObjectPointer<GtkTreeModel>(model);
}

}  // namespace

bool isView(gpointer widget) {
  static const GType kType = g_type_from_name("ThunarStandardView");
  return widget != nullptr && kType != 0 && g_type_is_a(G_OBJECT_TYPE(widget), kType) != FALSE;
}

GtkWidget* findAround(GtkWidget* widget) {
  while (widget != nullptr && !isView(widget))
    widget = gtk_widget_get_parent(widget);
  return widget;
}

std::vector<std::string> selectedUris(GtkWidget* view, std::size_t limit) {
  std::vector<std::string> uris;
  const FileList files = selectedFiles(view);
  for (const GList* file = files.get(); file != nullptr && uris.size() < limit; file = file->next) {
    const CharPointer uri(thunarx_file_info_get_uri(THUNARX_FILE_INFO(file->data)));
    if (uri != nullptr) uris.emplace_back(uri.get());
  }
  return uris;
}

std::optional<Place> placeOfCurrent(GtkWidget* view) {
  GtkWidget* child = gtk_bin_get_child(GTK_BIN(view));
  const ObjectPointer<GtkTreeModel> model = modelOf(child);
  if (model == nullptr) return std::nullopt;
  if (EXO_IS_ICON_VIEW(child)) {
    const PathPointer current = currentInIcons(EXO_ICON_VIEW(child));
    if (current == nullptr) return std::nullopt;
    return Place{.index = gtk_tree_path_get_indices(current.get())[0], .count = gtk_tree_model_iter_n_children(model.get(), nullptr)};
  }
  if (GTK_IS_TREE_VIEW(child)) {
    const PathPointer current = currentInTree(GTK_TREE_VIEW(child));
    if (current != nullptr) return placeInTree(GTK_TREE_VIEW(child), model.get(), current.get());
  }
  return std::nullopt;
}

void move(GtkWidget* view, int dx, int dy, bool wrap) {
  GtkWidget* child = gtk_bin_get_child(GTK_BIN(view));
  const ObjectPointer<GtkTreeModel> model = modelOf(child);
  if (model == nullptr) return;

  PathPointer path;
  if (EXO_IS_ICON_VIEW(child)) path = neighborInIcons(EXO_ICON_VIEW(child), model.get(), dx, dy, wrap);
  if (GTK_IS_TREE_VIEW(child)) path = neighborInTree(GTK_TREE_VIEW(child), model.get(), dx + dy, wrap);
  if (path == nullptr) return;
  const ObjectPointer<GObject> file = fileAt(model.get(), path.get());
  if (file == nullptr) return;
  GList files{.data = file.get(), .next = nullptr, .prev = nullptr};
  g_object_set(view, "selected-files", &files, nullptr);
}

void enter(GtkWidget* view, const std::string& uri) {
  const FileList files = selectedFiles(view);
  for (const GList* file = files.get(); file != nullptr; file = file->next) {
    const CharPointer candidate(thunarx_file_info_get_uri(THUNARX_FILE_INFO(file->data)));
    if (candidate == nullptr || uri != candidate.get()) continue;
    g_object_set(gtk_widget_get_toplevel(view), "current-directory", file->data, nullptr);
    return;
  }
}

}  // namespace peek_thunar::view_widget
