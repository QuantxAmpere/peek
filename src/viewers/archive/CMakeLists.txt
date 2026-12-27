peek_library(peek_viewer_archive URI Peek.Viewers.Archive DEPENDENCIES Peek.Session Peek.Ui Peek.Blocks
  SOURCES ArchiveDocument.cpp ArchiveDocument.hpp ArchiveReader.cpp ArchiveReader.hpp ArchiveRows.cpp ArchiveRows.hpp ArchiveTree.cpp
    ArchiveTree.hpp Names.cpp Names.hpp ZipDirectory.cpp ZipDirectory.hpp
  QML ArchiveView.qml
  RESOURCES warmup.zip
  LIBRARIES peek_ui PkgConfig::Archive)
