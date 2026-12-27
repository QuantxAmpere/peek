#pragma once

#include <QHash>
#include <QRectF>
#include <QString>
#include <QXmlStreamReader>
#include <set>

#include "viewers/office/Draft.hpp"
#include "viewers/office/ZipParts.hpp"

namespace peek {

// Reads the boxes on the slides of a PowerPoint file (pptx), with their text and pictures.
class SlidesReader {
 public:
  static Result<Draft> read(const QByteArray& path, const std::stop_token& stop);

 private:
  // Where the boxes for title, text and so on are, unless a slide says something else. By their type and
  // number.
  using Places = QHash<QString, QRectF>;

  struct Box {
    DraftBox box;
    QString type;  // of a placeholder, as in Places
    QString number;
    bool hasPlace = false;
  };

  explicit SlidesReader(const ZipParts& parts) : parts_(parts) {}

  Result<Draft> readAll(const std::stop_token& stop);
  std::vector<QByteArray> slides(QSizeF& page) const;
  Places placesOf(const QByteArray& layout) const;
  std::vector<DraftBox> readSlide(const QByteArray& name);
  // The current element is one of a shape; reads up to its end.
  static Box readShape(QXmlStreamReader& xml, const QHash<QString, QByteArray>& targets);
  static void readText(QXmlStreamReader& xml, Box& box);
  static QString readParagraph(QXmlStreamReader& xml, double size, bool hasBullets);

  const ZipParts& parts_;
  std::set<QByteArray> pictures_;
};

}  // namespace peek
