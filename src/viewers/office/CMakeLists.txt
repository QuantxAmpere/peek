peek_library(peek_viewer_office URI Peek.Viewers.Office DEPENDENCIES Peek.Blocks Peek.Session Peek.Text Peek.Ui Peek.Viewers.Pdf
  SOURCES Draft.cpp Draft.hpp FormatCode.cpp FormatCode.hpp NumberFormat.cpp NumberFormat.hpp OfficeConverter.cpp OfficeConverter.hpp OfficeDocument.cpp OfficeDocument.hpp OpenDocumentReader.cpp OpenDocumentReader.hpp
    RunLook.cpp RunLook.hpp Sheet.cpp Sheet.hpp SheetContent.cpp SheetContent.hpp SheetDocument.cpp SheetDocument.hpp SheetHeader.cpp SheetHeader.hpp SheetReader.cpp SheetReader.hpp
    SheetStyles.cpp SheetStyles.hpp SlidesReader.cpp SlidesReader.hpp WordReader.cpp WordReader.hpp WordStyles.cpp WordStyles.hpp Workbook.cpp Workbook.hpp ZipParts.cpp ZipParts.hpp
  QML OfficeView.qml SheetView.qml Waiting.qml
  RESOURCES warmup.docx warmup.xlsx
  LIBRARIES peek_ui peek_text peek_viewer_pdf PkgConfig::Archive)
