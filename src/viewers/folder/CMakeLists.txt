peek_library(peek_viewer_folder URI Peek.Viewers.Folder DEPENDENCIES Peek.Session Peek.Ui Peek.Blocks
  SOURCES FileKinds.cpp FileKinds.hpp FolderCounter.cpp FolderCounter.hpp FolderDocument.cpp FolderDocument.hpp FolderEntries.cpp
    FolderEntries.hpp FolderRows.cpp FolderRows.hpp
  QML FolderView.qml Shares.qml
  LIBRARIES peek_ui)
