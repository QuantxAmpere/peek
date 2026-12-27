peek_library(peek_viewer_other URI Peek.Viewers.Other DEPENDENCIES Peek.Blocks
  SOURCES BinaryDocument.cpp BinaryDocument.hpp HexRows.cpp HexRows.hpp OtherDocument.cpp OtherDocument.hpp
  QML BinaryView.qml HexView.qml OtherView.qml
  LIBRARIES peek_ui)
