#include "worker/CadFile.hpp"

#include <BRepTools.hxx>
#include <BRep_Builder.hxx>
#include <IGESCAFControl_Reader.hxx>
#include <Message.hxx>
#include <Message_Messenger.hxx>
#include <Message_ProgressIndicator.hxx>
#include <QFile>
#include <QFileInfo>
#include <STEPCAFControl_Reader.hxx>
#include <XCAFApp_Application.hxx>
#include <XCAFDoc_DocumentTool.hxx>
#include <XCAFDoc_ShapeTool.hxx>

#include "worker/Output.hpp"

namespace peek {
namespace {

using Qt::StringLiterals::operator""_s;

constexpr double kReading = 0.2;  // about that part of the time goes by before there is any progress to see

// OpenCASCADE calls it from several threads, but never at the same time.
class Progress : public Message_ProgressIndicator {
 protected:
  void Show(const Message_ProgressScope& /*scope*/, Standard_Boolean /*isForced*/) override {
    const double part = GetPosition();
    if (part - last_ < 0.01) return;
    last_ = part;
    Output::progress(kReading + (part * (1 - kReading)));
  }

 private:
  double last_ = 0;
};

Error broken(const QString& detail) {
  return {.kind = Error::Kind::kBroken, .detail = detail};
}

template <typename Reader>
Result<void> readInto(Reader& reader, const QByteArray& path, const Handle(TDocStd_Document) & document) {
  reader.SetNameMode(false);
  reader.SetLayerMode(false);
  reader.SetColorMode(true);
  if (reader.ReadFile(path.constData()) != IFSelect_RetDone)
    return std::unexpected(broken(u"It cannot be read."_s));
  Output::progress(kReading);
  const Handle(Message_ProgressIndicator) progress = new Progress;
  if (!reader.Transfer(document, progress->Start()))
    return std::unexpected(broken(u"There is no shape in it."_s));
  return {};
}

Result<void> readBrep(const QByteArray& path, const Handle(TDocStd_Document) & document) {
  TopoDS_Shape shape;
  if (!BRepTools::Read(shape, path.constData(), BRep_Builder()) || shape.IsNull())
    return std::unexpected(broken(u"There is no shape in it."_s));
  XCAFDoc_DocumentTool::ShapeTool(document->Main())->AddShape(shape, false);
  return {};
}

}  // namespace

Result<Handle(TDocStd_Document)> readCadFile(const QByteArray& path) {
  Message::DefaultMessenger()->ChangePrinters().Clear();
  Handle(TDocStd_Document) document;
  XCAFApp_Application::GetApplication()->NewDocument("BinXCAF", document);

  const QString suffix = QFileInfo(QFile::decodeName(path)).suffix().toLower();
  Result<void> read;
  if (suffix == u"brep") {
    read = readBrep(path, document);
  } else if (suffix == u"igs" || suffix == u"iges") {
    IGESCAFControl_Reader reader;
    read = readInto(reader, path, document);
  } else {
    STEPCAFControl_Reader reader;
    reader.SetPropsMode(false);
    reader.SetGDTMode(false);
    reader.SetMatMode(false);
    read = readInto(reader, path, document);
  }
  if (!read) return std::unexpected(read.error());
  return document;
}

}  // namespace peek
