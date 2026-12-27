peek_library(peek_viewer_pdf URI Peek.Viewers.Pdf DEPENDENCIES Peek.Blocks Peek.Session
  SOURCES MuPdf.cpp MuPdf.hpp PageLayout.cpp PageLayout.hpp PageNavigator.cpp PageNavigator.hpp PagePlace.hpp PdfDocument.cpp
    PdfDocument.hpp PdfLoader.cpp PdfLoader.hpp PdfSource.cpp PdfSource.hpp
  QML PdfView.qml
  RESOURCES warmup.pdf
  LIBRARIES peek_ui peek_blocks PkgConfig::MuPdf)
