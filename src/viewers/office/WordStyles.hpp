#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>
#include <map>
#include <vector>

#include "viewers/office/RunLook.hpp"

class QXmlStreamReader;

namespace peek {

// How a paragraph of a Word file looks. Lengths are points; what is not said comes from its style.
struct ParagraphLook {
  std::optional<double> before;
  std::optional<double> after;
  std::optional<double> lineHeight;  // 1 is the normal one
  std::optional<double> left;
  QString alignment;  // as in HTML
  int list = 0;       // 0: none
  int level = 0;      // in the list
  bool startsPage = false;
  RunLook run;

  void add(const ParagraphLook& other);
};

// The styles and lists of a Word file.
class WordStyles {
 public:
  WordStyles(const QByteArray& styles, const QByteArray& numbering);

  // The style with everything it is based on. An empty id means the default one.
  ParagraphLook paragraph(const QString& id) const;
  RunLook run(const QString& id) const;

  // How far a paragraph of a list is from the edge, in points. 0 if the file does not say.
  double indentOf(int list, int level) const;
  // What stands in front of the next paragraph of a list. Counts it.
  QString nextLabel(int list, int level);

  // The current element is `w:pPr` or `w:rPr`; reads up to its end.
  static ParagraphLook readParagraph(QXmlStreamReader& xml, QString* style = nullptr);
  static RunLook readRun(QXmlStreamReader& xml, QString* style = nullptr);

 private:
  struct Style {
    QString base;
    ParagraphLook look;
  };

  struct Level {
    QString format = QStringLiteral("bullet");
    QString text;  // "%1.%2"
    int start = 1;
    double left = 0;
  };

  void readStyles(const QByteArray& data);
  void readNumbering(const QByteArray& data);
  ParagraphLook resolve(const QString& id) const;

  QHash<QString, Style> styles_;
  QString defaultStyle_;
  ParagraphLook defaults_;
  QHash<int, std::map<int, Level>> kinds_;  // by the number of the kind of list, then by the level
  QHash<int, int> kindOf_;                  // of a list
  QHash<int, std::map<int, int>> counts_;   // of the items that were there already
};

}  // namespace peek
