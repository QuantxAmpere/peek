#pragma once

#include <QImage>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <atomic>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <stop_token>
#include <vector>

#include "core/Error.hpp"

struct fz_context;
struct fz_display_list;
struct fz_document;

namespace peek {

struct PageLink {
  QRectF area;     // in points from the corner of the page
  int page = -1;   // where it leads to, or -1 if it leads out of the document
  double top = 0;  // the place on that page, in points
  QString uri;
};

// A PDF, XPS or CBZ file. Can be used by many threads at once, and only by worker threads: everything here
// may take a while. The only file that knows MuPDF.
class MuPdf {
 public:
  static Result<std::shared_ptr<MuPdf>> open(const QByteArray& path);
  ~MuPdf();
  Q_DISABLE_COPY_MOVE(MuPdf)

  int pageCount() const { return pageCount_; }

  // In points. A page that is broken has the size of a sheet of paper.
  QSizeF pageSize(int page);

  // A piece of a page enlarged by `scale`. Null if the page is broken or nobody wants it any more.
  QImage render(int number, double scale, QRect pixels, const std::stop_token& stop);

  // The boxes of the paragraphs and pictures of a page.
  std::vector<QRectF> blocks(int number);

  // The links of a page, if the page was drawn already. Does not wait.
  std::shared_ptr<const std::vector<PageLink>> links(int page) const;

  // Lets go of everything that can be made again.
  void forgetPages();

 private:
  struct Page {
    std::shared_ptr<fz_display_list> list;
    QPointF corner;  // where the page begins in its own coordinates
    bool hasPhotos = false;
  };

  // A part of a page with photos that many tiles are cut from.
  struct Block {
    int page = 0;
    double scale = 0;
    QRect pixels;
    std::timed_mutex mutex;  // while it is being drawn
    QImage image;
  };

  explicit MuPdf(fz_document* document);

  // Waits for the document. Small tasks that nobody is waiting for step back.
  class Turn;

  Page page(int number);
  static QImage draw(const Page& page, double scale, QRect pixels, const std::stop_token& stop);
  QImage cutFromBlock(int number, const Page& page, double scale, QRect pixels, const std::stop_token& stop);
  std::shared_ptr<Block> block(int page, double scale, QRect pixels);

  fz_document* document_;
  int pageCount_ = 0;
  std::mutex documentMutex_;  // MuPDF allows one thread at a time to read a document
  std::atomic<int> waiting_ = 0;

  mutable std::mutex cacheMutex_;
  std::list<std::pair<int, Page>> pages_;  // the last ones that were drawn, newest first
  std::map<int, std::shared_ptr<const std::vector<PageLink>>> links_;
  std::list<std::shared_ptr<Block>> blocks_;  // newest first
};

}  // namespace peek
