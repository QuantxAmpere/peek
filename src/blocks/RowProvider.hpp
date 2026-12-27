#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QColor>
#include <QImage>
#include <QObject>
#include <QString>
#include <cstdint>
#include <vector>

#include "blocks/Ink.hpp"

namespace peek {

enum class RowFont : std::uint8_t { kMono, kUi };

// A text in a row, on one line.
struct RowPiece {
  double x = 0;
  double width = 0;  // 0: as wide as it is; else what does not fit is cut off with an ellipsis
  QString text;
  TextStyle style;
  std::vector<TextSpan> spans;  // what looks different
  RowFont font = RowFont::kMono;
  bool isRight = false;     // aligned; needs a width
  bool isCentered = false;  // the same
  QColor color = {};        // from the file; else the one of the style
  QColor fill = {};         // of the whole place, from the top of the row to its bottom
  QColor swatch = {};       // a small square of this color in front of the text
  QImage picture = {};      // at x, in the size that it has on the screen
};

// What a provider needs to know to place its pieces. In pixels of the interface.
struct RowMetrics {
  double character = 8;  // width of a monospaced one
  double fontSize = 13;
  double left = 0;  // what is seen of the row, with some room on both sides
  double right = 0;
  double pixels = 1;  // of the screen, per pixel of the interface
};

// Something with rows of the same height, however many: lines of a text, a tree, a table. Lives on the GUI
// thread and must be quick: pieces() is called while scrolling.
class RowProvider : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents have them")
  Q_PROPERTY(double count READ countForQml NOTIFY countChanged)
  Q_PROPERTY(double largestNumber READ largestNumberForQml NOTIFY countChanged)

 public:
  using QObject::QObject;

  virtual qint64 count() const = 0;

  // What RowNumbers says next to a row. Nothing for 0.
  virtual qint64 numberOf(qint64 row) const { return row + 1; }

  virtual qint64 largestNumber() const { return count(); }

  virtual void pieces(qint64 row, const RowMetrics& metrics, std::vector<RowPiece>& into) = 0;

  // Whether pieces() leaves out what is not between left and right.
  virtual bool isWide() const { return false; }

 Q_SIGNALS:
  void countChanged();
  void reset();                              // everything is different now
  void rowsChanged(qint64 from, qint64 to);  // the ones in between look different

 private:
  double countForQml() const { return static_cast<double>(count()); }

  double largestNumberForQml() const { return static_cast<double>(largestNumber()); }
};

}  // namespace peek
