peek_library(peek_viewer_font URI Peek.Viewers.Font DEPENDENCIES Peek.Session Peek.Ui Peek.Blocks
  SOURCES FontDocument.cpp FontDocument.hpp FontFace.cpp FontFace.hpp FontFacts.cpp FontFacts.hpp FontText.cpp FontText.hpp GlyphRows.cpp
    GlyphRows.hpp LetterOutline.cpp LetterOutline.hpp
  QML FontView.qml
  LIBRARIES peek_ui PkgConfig::FreeType PkgConfig::HarfBuzz PkgConfig::Icu)
