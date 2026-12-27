#pragma once

#include <QColor>
#include <QHash>
#include <QRectF>
#include <QString>
#include <QTextLayout>
#include <memory>
#include <span>
#include <variant>
#include <vector>

namespace peek {

struct FlowText {
  std::shared_ptr<const QTextLayout> layout;  // finished; drawn at the upper left corner of the area
};

struct FlowBox {
  QColor fill;
  QColor edge;
  double radius = 0;
};

struct FlowPicture {
  QString path;
};

struct FlowFragment {
  QRectF area;
  std::variant<FlowText, FlowBox, FlowPicture> what;
};

struct FlowLink {
  QRectF area;
  QString target;
};

// A document of text, boxes and pictures, with a place for everything. Made by a job for one width; does not
// change after finish(). What comes later is drawn on top.
struct FlowLayout {
  std::vector<FlowFragment> fragments;
  std::vector<FlowLink> links;
  std::vector<double> landmarks;   // tops of the paragraphs: the same ones whatever the width is
  QHash<QString, double> anchors;  // places that links can lead to
  double width = 0;
  double height = 0;

  void finish();

  // The indices of what could be seen between two heights, from the first up to before the last.
  std::pair<std::size_t, std::size_t> between(double top, double bottom) const;

  // The height in this layout that belongs to one in another of the same document.
  double placeOf(double y, const FlowLayout& other) const;

 private:
  std::vector<double> bottoms_;  // the lowest so far
  std::vector<double> tops_;     // the highest from here on
};

}  // namespace peek
