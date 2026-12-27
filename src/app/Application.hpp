#pragma once

#include <QGuiApplication>

namespace peek {

// The application, which in debug builds and while tracing notices every event that keeps the GUI thread busy
// for longer than a frame.
class Application : public QGuiApplication {
  Q_OBJECT

 public:
  Application(int& argc, char** argv);

  bool notify(QObject* receiver, QEvent* event) override;

 private:
  bool watching_ = false;
  int depth_ = 0;
};

}  // namespace peek
