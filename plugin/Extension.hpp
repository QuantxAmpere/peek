#pragma once

#include <gtk/gtk.h>
#include <cstdint>
#include <map>
#include <set>
#include <string>

#include "Connection.hpp"

namespace peek_thunar {

// Listens to Thunar's windows and views and talks to the daemon about them. There is one, and it lives as
// long as Thunar.
class Extension {
 public:
  explicit Extension(GtkApplication* application);
  Extension(const Extension&) = delete;
  Extension& operator=(const Extension&) = delete;
  Extension(Extension&&) = delete;
  Extension& operator=(Extension&&) = delete;
  ~Extension() = default;

 private:
  void addWindow(GtkWindow* window);
  void scan(GtkWidget* widget);
  void addNotebook(GtkWidget* notebook);
  std::uint64_t addView(GtkWidget* view);
  void removeView(GObject* view);
  void focusChanged(GtkWindow* window, GtkWidget* focus);
  bool spacePressed(GtkWindow* window);
  void selectionChanged(GtkWidget* view);
  void sendSelection();
  void receive(const std::string& line);
  GtkWidget* findView(std::uint64_t number) const;
  void hide(GtkWidget* window);
  void show(GtkWidget* window);
  void showAll();

  Connection connection_;
  std::map<GObject*, std::uint64_t> views_;
  std::uint64_t nextNumber_ = 1;
  GtkWidget* active_ = nullptr;  // the view that had the focus last; only this one tells about its selection
  guint selectionTimer_ = 0;
  std::set<GtkWidget*> hidden_;  // windows that wait for a program to be closed
};

}  // namespace peek_thunar
