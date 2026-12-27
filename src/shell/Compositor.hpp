#pragma once

#include <QObject>
#include <QSize>
#include <cstdint>
#include <memory>
#include <optional>

namespace peek {

// What Wayland does not let a normal window do. One implementation per compositor that can.
class Compositor : public QObject {
  Q_OBJECT

 public:
  enum class Target : std::uint8_t {
    kProgram,  // the program that was just started
    kOrigin,   // the window that the preview was opened from
  };

  explicit Compositor(QObject* parent = nullptr) : QObject(parent) {}

  // Of the monitor that the preview will open on. Kept up to date by events, never asks.
  virtual std::optional<QSize> currentMonitorSize() const = 0;
  // Space was pressed: the active window is the one to come back to.
  virtual void rememberOrigin() = 0;
  virtual void focusOrigin() = 0;
  // A program is being started. Decides who has the focus once its window is there.
  virtual void focusNextWindow(Target target) = 0;

  static std::unique_ptr<Compositor> create();

 Q_SIGNALS:
  // Another program has a new window, or one that it had already and wants to be looked at.
  void windowOpened(const QByteArray& window, const QByteArray& program);
  void windowClosed(const QByteArray& window);
};

// For compositors that peek does not know. They give the focus back on their own when the preview closes.
class NullCompositor : public Compositor {
  Q_OBJECT

 public:
  using Compositor::Compositor;

  std::optional<QSize> currentMonitorSize() const override { return std::nullopt; }

  void rememberOrigin() override {}

  void focusOrigin() override {}

  void focusNextWindow(Target /*target*/) override {}
};

}  // namespace peek
