#include "Extension.hpp"

#include <algorithm>
#include <utility>

#include "Json.hpp"
#include "ViewWidget.hpp"

namespace peek_thunar {
namespace {

constexpr guint kSelectionSettles = 8;  // milliseconds; the signal often comes twice, first with an empty list
constexpr std::size_t kMaxUris = 1000;
constexpr auto kKnown = "peek-known";  // marks widgets that are being listened to already

std::string uriList(const std::vector<std::string>& uris) {
  std::string list;
  for (const std::string& uri : uris)
    list += (list.empty() ? "" : ",") + json::quote(uri);
  return "[" + list + "]";
}

// The selected files of a view, and where the current one is.
std::string filesOf(GtkWidget* view, const std::vector<std::string>& uris) {
  std::string fields = R"(,"uris":)" + uriList(uris);
  if (uris.size() != 1) return fields;
  const auto place = view_widget::placeOfCurrent(view);
  if (place) fields += R"(,"index":)" + std::to_string(place->index) + R"(,"count":)" + std::to_string(place->count);
  return fields;
}

// True the first time it is asked about a widget.
bool isNew(gpointer widget) {
  if (g_object_get_data(G_OBJECT(widget), kKnown) != nullptr) return false;
  g_object_set_data(G_OBJECT(widget), kKnown, widget);
  return true;
}

}  // namespace

Extension::Extension(GtkApplication* application) : connection_({.connected = [this] { sendSelection(); }, .line = [this](const std::string& line) { receive(line); }, .broken = [this] { showAll(); }}) {
  for (GList* window = gtk_application_get_windows(application); window != nullptr; window = window->next) {
    addWindow(GTK_WINDOW(window->data));
  }
  const auto added = +[](GtkApplication*, GtkWindow* window, Extension* self) { self->addWindow(window); };
  g_signal_connect(application, "window-added", G_CALLBACK(added), this);
}

void Extension::addWindow(GtkWindow* window) {
  if (!isNew(window)) return;
  const auto key = +[](GtkWidget* widget, const GdkEventKey* event, Extension* self) -> gboolean {
    const auto modifiers = event->state & gtk_accelerator_get_default_mod_mask();
    if (event->keyval != GDK_KEY_space || modifiers != 0) return FALSE;
    return self->spacePressed(GTK_WINDOW(widget)) ? TRUE : FALSE;
  };
  g_signal_connect(window, "key-press-event", G_CALLBACK(key), this);
  const auto focus = +[](GtkWindow* self, GtkWidget* widget, Extension* extension) { extension->focusChanged(self, widget); };
  g_signal_connect(window, "set-focus", G_CALLBACK(focus), this);
  const auto activated = +[](GtkWindow* self, GParamSpec*, Extension* extension) {
    if (gtk_window_is_active(self) != FALSE) extension->focusChanged(self, gtk_window_get_focus(self));
  };
  g_signal_connect(window, "notify::is-active", G_CALLBACK(activated), this);
  // Closed, or shown by Thunar itself, for example for a new tab.
  const auto notHidden = +[](GtkWidget* widget, Extension* extension) { extension->hidden_.erase(widget); };
  g_signal_connect(window, "map", G_CALLBACK(notHidden), this);
  g_signal_connect(window, "destroy", G_CALLBACK(notHidden), this);
  scan(GTK_WIDGET(window));
}

void Extension::scan(GtkWidget* widget) {
  if (view_widget::isView(widget)) {
    addView(widget);
    return;
  }
  if (GTK_IS_NOTEBOOK(widget)) addNotebook(widget);
  if (!GTK_IS_CONTAINER(widget)) return;
  const auto each = [](GtkWidget* child, gpointer self) { static_cast<Extension*>(self)->scan(child); };
  gtk_container_forall(GTK_CONTAINER(widget), each, this);
}

void Extension::addNotebook(GtkWidget* notebook) {
  if (!isNew(notebook)) return;
  const auto added = +[](GtkNotebook*, GtkWidget* page, guint, Extension* self) { self->scan(page); };
  g_signal_connect(notebook, "page-added", G_CALLBACK(added), this);
}

std::uint64_t Extension::addView(GtkWidget* view) {
  const auto [entry, isAdded] = views_.try_emplace(G_OBJECT(view), nextNumber_);
  if (!isAdded) return entry->second;
  ++nextNumber_;
  if (active_ == nullptr) active_ = view;
  const auto changed = +[](GtkWidget* widget, GParamSpec*, Extension* self) { self->selectionChanged(widget); };
  g_signal_connect(view, "notify::selected-files", G_CALLBACK(changed), this);
  const auto destroyed = [](gpointer self, GObject* object) { static_cast<Extension*>(self)->removeView(object); };
  g_object_weak_ref(G_OBJECT(view), destroyed, this);
  return entry->second;
}

void Extension::removeView(GObject* view) {
  const auto entry = views_.find(view);
  if (entry == views_.end()) return;
  connection_.send(R"({"type":"gone","view":)" + std::to_string(entry->second) + "}\n");
  views_.erase(entry);
  // Only the address is left of it.
  if (static_cast<void*>(active_) == static_cast<void*>(view)) active_ = nullptr;
}

void Extension::focusChanged(GtkWindow* window, GtkWidget* focus) {
  GtkWidget* view = view_widget::findAround(focus);
  if (view == nullptr) return;
  // The split view has a notebook of its own, which appears later than the window.
  if (!views_.contains(G_OBJECT(view))) scan(GTK_WIDGET(window));
  addView(view);
  if (std::exchange(active_, view) != view) selectionChanged(view);
}

bool Extension::spacePressed(GtkWindow* window) {
  const gint64 now = g_get_monotonic_time();
  GtkWidget* view = view_widget::findAround(gtk_window_get_focus(window));
  if (view == nullptr) return false;
  const std::vector<std::string> uris = view_widget::selectedUris(view, kMaxUris);
  if (uris.empty()) return false;
  active_ = view;
  connection_.sendPreview(R"({"type":"preview","view":)" + std::to_string(addView(view)) + filesOf(view, uris) + R"(,"time":)" + std::to_string(now * 1000) + "}\n");
  return true;
}

void Extension::selectionChanged(GtkWidget* view) {
  if (view != active_) return;
  if (selectionTimer_ != 0) g_source_remove(selectionTimer_);
  const auto settled = [](gpointer self) -> gboolean {
    static_cast<Extension*>(self)->selectionTimer_ = 0;
    static_cast<Extension*>(self)->sendSelection();
    return G_SOURCE_REMOVE;
  };
  selectionTimer_ = g_timeout_add(kSelectionSettles, settled, this);
}

void Extension::sendSelection() {
  if (active_ == nullptr) return;
  connection_.send(R"({"type":"selection","view":)" + std::to_string(addView(active_)) + filesOf(active_, view_widget::selectedUris(active_, kMaxUris)) + "}\n");
}

void Extension::receive(const std::string& line) {
  const auto message = json::parse(line);
  if (!message) return;
  GtkWidget* view = findView(static_cast<std::uint64_t>(json::numberAt(*message, "view")));
  if (view == nullptr) return;
  const std::string type = json::stringAt(*message, "type");
  const auto direction = [&message](const char* key) { return static_cast<int>(std::clamp(json::numberAt(*message, key), -1LL, 1LL)); };
  if (type == "move") view_widget::move(view, direction("dx"), direction("dy"), json::numberAt(*message, "wrap") != 0);
  if (type == "enter") view_widget::enter(view, json::stringAt(*message, "uri"));

  GtkWidget* window = gtk_widget_get_toplevel(view);
  if (!GTK_IS_WINDOW(window)) return;
  // Like with its button, so that Thunar can ask about its tabs.
  if (type == "close") gtk_window_close(GTK_WINDOW(window));
  if (type == "hide") hide(window);
  if (type == "show") show(window);
}

// It keeps everything: the folder, the selection, its tabs. Only the desktop does not know it any more.
void Extension::hide(GtkWidget* window) {
  gtk_widget_hide(window);
  hidden_.insert(window);
}

void Extension::show(GtkWidget* window) {
  if (hidden_.contains(window)) gtk_window_present(GTK_WINDOW(window));
}

// Nobody would do it later.
void Extension::showAll() {
  for (GtkWidget* window : std::set(hidden_))
    show(window);
}

GtkWidget* Extension::findView(std::uint64_t number) const {
  const auto entry = std::ranges::find_if(views_, [number](const auto& each) { return each.second == number; });
  return entry == views_.end() ? nullptr : GTK_WIDGET(entry->first);
}

}  // namespace peek_thunar
