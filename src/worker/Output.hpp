#pragma once

#include <QString>

namespace peek {

// What peek-worker tells the daemon: one line of JSON each.
class Output {
 public:
  static void progress(double part);
  static void done();
  static void error(const QString& what, bool isTooLarge = false);
};

}  // namespace peek
