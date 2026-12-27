#pragma once

#include <QXmlStreamReader>
#include <set>

#include "viewers/office/Draft.hpp"
#include "viewers/office/WordStyles.hpp"
#include "viewers/office/ZipParts.hpp"

namespace peek {

// Reads the text of a Word file (docx) as HTML.
class WordReader {
 public:
  static Result<Draft> read(const QByteArray& path, const std::stop_token& stop);

 private:
  explicit WordReader(const ZipParts& parts);

  void readBody(const std::stop_token& stop);
  void readParagraph();
  void readRun(const RunLook& around, QString& into);
  void readPicture(QString& into);
  void readTable();
  void readCell();
  void readPage(const QByteArray& body);

  static constexpr auto kBody = "word/document.xml";

  Draft draft_;
  QXmlStreamReader xml_;
  WordStyles styles_;
  QHash<QString, QByteArray> targets_;
  std::set<QByteArray> pictures_;  // that the text needs
  bool startsPage_ = false;
};

}  // namespace peek
