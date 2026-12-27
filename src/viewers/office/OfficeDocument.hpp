#pragma once

#include <memory>

#include "session/Document.hpp"
#include "session/ViewerRegistry.hpp"
#include "viewers/office/OfficeConverter.hpp"
#include "viewers/pdf/PdfDocument.hpp"

namespace peek {

// A text or a presentation of an Office program. LibreOffice makes a PDF of it, which takes some seconds.
// Until then there is a draft, which is a PDF, too: our own, made of the text of the file.
class OfficeDocument : public Document {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Documents come from the session")
  Q_PROPERTY(peek::PdfDocument* draft READ draft NOTIFY draftChanged)
  Q_PROPERTY(peek::PdfDocument* pdf READ pdf NOTIFY pdfChanged)

 public:
  static const ViewerType kType;

  OfficeDocument(const FileInfo& info, const Context& context);
  ~OfficeDocument() override;
  Q_DISABLE_COPY_MOVE(OfficeDocument)

  void load(JobPriority priority) override;
  void activate() override;
  void deactivate() override;
  qint64 memoryCost() const override;

  PdfDocument* draft() const { return draft_.get(); }

  PdfDocument* pdf() const { return pdf_.get(); }

  // The real pages have taken its place.
  Q_INVOKABLE void dropDraft();

 Q_SIGNALS:
  void draftChanged();
  void pdfChanged();

 private:
  bool isWarmUp() const { return info().path.startsWith(':'); }

  void convert();
  void makeDraft();
  void showDraft();
  void showPdf();
  std::unique_ptr<PdfDocument> open(const QString& path, bool isDraft);
  void describe();

  Context context_;
  std::shared_ptr<OfficeConverter> converter_;
  JobPriority priority_ = JobPriority::kInteractive;
  QString output_;  // where the PDF is, or will be
  std::unique_ptr<PdfDocument> draft_;
  std::unique_ptr<PdfDocument> pdf_;
  Job looking_;
  Job drafting_;
  Job removing_;
  bool isWaiting_ = false;  // for LibreOffice
  bool isActive_ = false;
};

}  // namespace peek
