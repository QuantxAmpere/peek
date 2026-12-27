#pragma once

#include <QObject>
#include <QTimer>
#include <deque>
#include <functional>

namespace peek {

// Prepares everything that makes the first preview slow, one step at a time and only while nothing is shown.
class WarmUp : public QObject {
  Q_OBJECT

 public:
  // `isIdle` says whether the next step may run now.
  explicit WarmUp(std::function<bool()> isIdle, QObject* parent = nullptr);

  void add(QByteArray name, std::function<void()> step);  // on the GUI thread, 150 ms at most
  void start();

  bool isDone() const { return steps_.empty(); }

 Q_SIGNALS:
  void done();

 private:
  struct Step {
    QByteArray name;
    std::function<void()> run;
  };

  void next();

  std::function<bool()> isIdle_;
  std::deque<Step> steps_;
  QTimer timer_;
};

}  // namespace peek
