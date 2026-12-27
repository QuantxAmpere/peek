#pragma once

#include <QString>

namespace peek {

// What peek-worker tells the daemon: one line of JSON each.
class Output {
 public:
  static void progress(double part);
  // A part of the output file is complete: "edges" or "faces".
  static void block(QLatin1StringView what, qint64 offset, qint64 size);
  static void done();
  static void error(const QString& what, bool isTooLarge = false);
};

}  // namespace peek
