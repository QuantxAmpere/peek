#pragma once

#include <QList>
#include <QRectF>
#include <QTimer>
#include <QUrl>

#include "blocks/TileProvider.hpp"
#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/pdf/PageLayout.hpp"
#include "viewers/pdf/PagePlace.hpp"
#include "viewers/pdf/PdfLoader.hpp"

namespace peek {

// A link at a place in a document: to a page, or out into the world.
struct PdfLinkTarget {
  Q_GADGET
  QML_VALUE_TYPE(pdfLinkTarget)
  Q_PROPERTY(int page MEMBER page)  // -1 for none
  Q_PROPERTY(double top MEMBER top)
  Q_PROPERTY(QUrl url MEMBER url)
  Q_PROPERTY(bool valid READ isValid)

 public:
  bool isValid() const { return page >= 0 || !url.isEmpty(); }

  int page = -1;
  double top = 0;
  QUrl url;
};

// The pages of a PDF, XPS or CBZ file.
class PdfDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(peek::TileProvider* tiles READ tiles CONSTANT)
  // The boxes of the paragraphs and pictures on the page that is seen first, as places of the content.
  Q_PROPERTY(QList<QRectF> boxes READ boxes NOTIFY boxesChanged)

 public:
  static const ViewerType kType;

  // For a PDF that was made from another file.
  struct Origin {
    QByteArray name;       // under which the place is remembered
    PagePlace firstPlace;  // if none is
    bool isDraft = false;  // the place is not worth remembering
  };

  PdfDocument(const FileInfo& info, const Context& context);
  PdfDocument(const FileInfo& info, const Context& context, Origin origin);
  ~PdfDocument() override;
  Q_DISABLE_COPY_MOVE(PdfDocument)

  void load(JobPriority priority) override;
  void activate() override;
  void deactivate() override;

  qint64 memoryCost() const override;

  TileProvider* tiles() { return &tiles_; }

  const QList<QRectF>& boxes() const { return boxes_; }

  const PageLayout& layout() const { return layout_; }  // empty until the file is open

  const PagePlace& place() const { return place_; }

  QString pageOfPages() const;  // "3 / 21"

  // The view tells where the user is.
  void moveTo(const PagePlace& place, int currentPage);
  // How large pages are shown in this window, so that the next preload draws them in that size.
  static void rememberSheet(double width, double viewHeight, double unit);

  Q_INVOKABLE peek::PdfLinkTarget linkAt(QPointF place) const;

 Q_SIGNALS:
  void layoutChanged();
  void boxesChanged();

 private:
  PdfRequest request(bool isPreload) const;
  void take(PdfStep step);
  void measure(JobPriority priority);
  void findBoxes(JobPriority priority);
  void setSizes(std::vector<QSizeF> sizes);
  void savePlace();
  void describe();

  Origin origin_;
  JobPool& jobs_;
  Positions& positions_;
  TileProvider tiles_;
  std::shared_ptr<MuPdf> file_;
  PageLayout layout_;
  std::map<int, PdfSource::Overview> overviews_;
  QList<QRectF> boxes_;
  PagePlace place_;
  int currentPage_ = 0;
  bool isMeasured_ = false;
  QTimer saveTimer_;
  Job loading_;
  Job measuring_;
  Job findingBoxes_;
  Job redrawing_;
};

}  // namespace peek
