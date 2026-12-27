#pragma once

#include <QByteArray>
#include <QHash>
#include <QMarginsF>
#include <QRectF>
#include <QString>
#include <stop_token>
#include <vector>

#include "core/Error.hpp"

namespace peek {

// Something with a place on a slide. In points.
struct DraftBox {
  QRectF area;
  QString html;
  QString picture;  // a name in Draft::pictures
};

// What an Office file looks like at a first glance: its text, with the most important of its looks. Good
// enough to read in until LibreOffice is done.
struct Draft {
  QSizeF page{595.3, 841.9};  // points
  QMarginsF margins{70.9, 70.9, 70.9, 70.9};
  QString html;                               // flows over as many pages as it takes, or else there are
  std::vector<std::vector<DraftBox>> slides;  // with a page for each
  QHash<QString, QByteArray> pictures;        // files, by the names that the text has for them

  static constexpr qsizetype kMostText = 60'000;  // characters of HTML
  static constexpr std::size_t kMostSlides = 20;

  static Result<Draft> read(const QByteArray& path, const QString& suffix, const std::stop_token& stop);

  // As a PDF.
  bool write(const QString& output) const;
};

}  // namespace peek
