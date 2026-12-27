#pragma once

#include <QXmlStreamReader>
#include <set>

#include "viewers/office/Draft.hpp"
#include "viewers/office/WordStyles.hpp"
#include "viewers/office/ZipParts.hpp"

namespace peek {

// Reads the text or the slides of an OpenDocument file (odt, odp).
class OpenDocumentReader {
 public:
  static Result<Draft> read(const QByteArray& path, const std::stop_token& stop);

 private:
  struct Style {
    QString base;
    ParagraphLook look;
  };

  void readStyles(const QByteArray& data);
  ParagraphLook look(const QString& style) const;
  void readBody(const std::stop_token& stop);
  void readFrame();
  // The current element is a paragraph or a heading.
  QString readParagraph();
  QString readTable();
  // Paragraphs, lists and tables up to the end of the current element.
  QString readTexts(const std::stop_token& stop);

  Draft draft_;
  QXmlStreamReader xml_;
  QHash<QString, Style> styles_;
  std::set<QByteArray> pictures_;
  int listLevel_ = 0;
  bool startsItem_ = false;
};

}  // namespace peek
