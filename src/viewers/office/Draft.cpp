#include "viewers/office/Draft.hpp"

#include <QAbstractTextDocumentLayout>
#include <QEventLoop>
#include <QImage>
#include <QPainter>
#include <QPdfWriter>
#include <QTextDocument>
#include <QUrl>

#include "viewers/office/OpenDocumentReader.hpp"
#include "viewers/office/SlidesReader.hpp"
#include "viewers/office/WordReader.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_L1;
using Qt::StringLiterals::operator""_s;

constexpr double kOutside = 8;
constexpr double kPixels = 96.0 / 72;  // that a QTextDocument has per point

// Paper is white, whatever the theme is.
void draw(QPainter& painter, const QTextDocument& text, const QRectF& clip) {
  QAbstractTextDocumentLayout::PaintContext context;
  context.palette.setColor(QPalette::Text, Qt::black);
  context.clip = clip;
  painter.setClipRect(clip);
  text.documentLayout()->draw(&painter, context);
}

void prepare(QTextDocument& text, const QHash<QString, QByteArray>& pictures) {
  text.setUndoRedoEnabled(false);
  text.setUseDesignMetrics(true);
  text.setDocumentMargin(0);
  for (const auto& [name, data] : pictures.asKeyValueRange())
    text.addResource(QTextDocument::ImageResource, QUrl(name), QImage::fromData(data));
}

}  // namespace

Result<Draft> Draft::read(const QByteArray& path, const QString& suffix, const std::stop_token& stop) {
  if (suffix.startsWith("do"_L1) && suffix != "doc"_L1) return WordReader::read(path, stop);
  if (suffix.startsWith('p'_L1) && suffix.size() == 4) return SlidesReader::read(path, stop);
  if (suffix.startsWith('o'_L1)) return OpenDocumentReader::read(path, stop);
  // The old formats are too much for a draft: an empty sheet.
  Draft empty;
  if (suffix.startsWith('p'_L1)) {
    empty.page = {720, 540};
    empty.slides.emplace_back();
  }
  return empty;
}

bool Draft::write(const QString& output) const {
  // A QTextDocument starts timers, although it does not need them here, and Qt complains in a thread without
  // one of these.
  const QEventLoop loop;
  QPdfWriter writer(output);
  writer.setPageSize(QPageSize(page, QPageSize::Point, {}, QPageSize::ExactMatch));
  writer.setPageMargins({});
  QPainter painter;
  if (!painter.begin(&writer)) return false;
  const double scale = writer.logicalDpiX() / 96.0;

  if (slides.empty()) {
    const QSizeF inside = page.shrunkBy(margins) * kPixels;
    QTextDocument text;
    prepare(text, pictures);
    text.setPageSize(inside);
    text.setHtml(html);
    const int count = text.pageCount();
    for (int i = 0; i < count; ++i) {
      if (i > 0) writer.newPage();
      painter.save();
      painter.scale(scale, scale);
      painter.translate(margins.left() * kPixels, (margins.top() * kPixels) - (i * inside.height()));
      // Tables stand out a little on both sides.
      draw(painter, text, QRectF({0, i * inside.height()}, inside).adjusted(-kOutside, 0, kOutside, 0));
      painter.restore();
    }
    return painter.end();
  }

  bool isFirst = true;
  for (const std::vector<DraftBox>& slide : slides) {
    if (!std::exchange(isFirst, false)) writer.newPage();
    for (const DraftBox& box : slide) {
      painter.save();
      painter.scale(scale, scale);
      const QRectF area(box.area.topLeft() * kPixels, box.area.size() * kPixels);
      if (const QImage image = QImage::fromData(pictures.value(box.picture)); !image.isNull()) {
        painter.drawImage(area, image);
      } else {
        // Where something is that cannot be shown yet, a frame says so.
        painter.setPen(QPen(QColor(0, 0, 0, box.html.isEmpty() ? 50 : 20), 1));
        painter.drawRect(area);
        QTextDocument text;
        prepare(text, {});
        text.setTextWidth(area.width());
        text.setHtml(box.html);
        painter.translate(area.topLeft());
        draw(painter, text, {{0, 0}, QSizeF(area.width(), std::max(area.height(), text.size().height()))});
      }
      painter.restore();
    }
  }
  return painter.end();
}

}  // namespace peek
