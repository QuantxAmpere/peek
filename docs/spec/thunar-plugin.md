# Thunar plugin

`plugin/`, built as `libpeek-thunar.so`, C++ without Qt. It links only `thunarx-3`, `exo-2` and `gtk+-3.0`, which Thunar has
loaded already. It must never make Thunar slow or unstable: no blocking call, no threads, no exceptions out of a callback.

Everything here was tried out with a prototype; see "Verified" in [README.md](README.md#verified).

## Loading

Thunar wants three exported C functions: `thunar_extension_initialize(ThunarxProviderPlugin*)`,
`thunar_extension_shutdown()` and `thunar_extension_list_types(const GType**, gint*)`. The plugin registers no types (count
0) and calls `thunarx_provider_plugin_set_resident(plugin, TRUE)`, so that it stays loaded.

Thunar loads it with its first window, also when it runs as `thunar --daemon`. `initialize` only schedules a `g_idle_add`;
in there:

1. `g_application_get_default()` is the `ThunarApplication`, a `GtkApplication`. Connect `window-added`, and treat the
   windows from `gtk_application_get_windows()` the same way.
2. For each window: connect `key-press-event`, then walk its children and look for `GtkNotebook` (connect `page-added`) and
   views. New tabs, the split view and a change of the view type all arrive through `page-added`.

A **view** is a widget with `g_type_is_a(type, g_type_from_name("ThunarStandardView"))`. Give it a number, connect
`notify::selected-files`, and send `gone` when it is destroyed (`g_object_weak_ref`).

## Space

`key-press-event` on the window: if the key is `GDK_KEY_space` without modifiers (`gtk_accelerator_get_default_mod_mask()`),
walk from `gtk_window_get_focus()` up through the parents to a view. If there is one and something is selected in it, send
`preview` with the event's time taken at the top of the handler, and return `TRUE`. In every other case return `FALSE`.

Nothing else is needed for typing: text fields are not inside a view, the rename dialog is its own window, and type-ahead
search has its own popup that takes the keys.

## Selection

`selected-files` is a `GList` of objects that implement `ThunarxFileInfo`; `thunarx_file_info_get_uri()` gives the URI, and
`thunarx_file_info_list_free()` frees the list.

The signal often comes twice, first with an empty list. So on each signal (re)start an 8 ms timeout and send `selection`
from it. Send at most 1000 URIs. Only the view that had the focus last sends its changes.

## Moving

The child of a view (`gtk_bin_get_child`) is an `ExoIconView` (icon and compact view) or a `GtkTreeView` (details). Get its
`model` property, find the neighbor of the current row, and set the view's `selected-files` to a list with the neighbor's
file. That selects it, moves the cursor and scrolls, without the focus. The file is the value of the first column whose type
is an object that implements `ThunarxFileInfo`.

- **Icon and compact view:** the current item is the one from `exo_icon_view_get_cursor()`, or else the first selected one.
  Go through the items with `exo_icon_view_get_item_row()` and `_column()` and take the one at `row + dy`, `column + dx`. At
  the end of a row, `dx` goes on to the next or previous item. With `dy` into a shorter last row, take its last item.
- **Details view:** `dy` goes to the next or previous visible row, also into and out of expanded folders
  (`gtk_tree_view_row_expanded`). `dx` does the same as `dy`.
- With `wrap`, the first file comes after the last one, and the last one before the first. Without it, nothing happens there.

`exo_icon_view_get_item_row()` looks at one item at a time, so searching is linear. Start at the current item and go
outwards; that keeps it fast in folders with 100 000 files.

With `dx` and `dy` both set, the icon and the compact view go to the next item in their order, whichever way they fill.

The place of the current file goes along with `selection` and `preview`: the index of its row and the number of all rows. In the
details view, the rows of open folders count, too. It is only sent when the selection changes, so a file that is added later
counts from the next move on.

## Entering a folder

`enter` sets the window's `current-directory` property to the selected file object, after checking that its URI matches.

## Hiding a window

`hide` is `gtk_widget_hide()` on the window, `show` is `gtk_window_present()`, `close` is `gtk_window_close()`. `Extension` knows which
windows it has hidden and shows them when the connection breaks. A window that Thunar shows by itself is not hidden any more.

## Connection

`GSocketClient`, asynchronous, one connection per Thunar process. Outgoing lines go through a queue, so nothing waits. When
the connection breaks: try again after 0.1, 0.5, 2, then every 10 seconds, and send `hello` and the current selection again.
If Space is pressed without a connection, keep the `preview`, start `systemctl --user start peek.service` with
`g_spawn_async` (or `peek --daemon` if that fails), try again every 50 ms for 3 seconds, and then give up quietly.

## Tests

- Unit tests for finding the neighbor, with a fake grid.
- `tests/e2e/*.sh` in `tools/headless`, at the same time in sessions of their own, with `THUNARX_ENABLE_CUSTOM_DIRS=TRUE THUNARX_DIRS=build/dev/plugin thunar`:
  icon view, details view, new tab, split view, typing spaces in search, rename and location bar, several selected files,
  entering a folder. It checks with `peek --state`.
